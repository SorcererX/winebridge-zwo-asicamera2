/*
 * winebridge-zwo-asicamera2: a Wine builtin ASICamera2.dll that forwards ZWO ASI SDK calls from
 * Windows programs to ZWO's native Linux libASICamera2.so.
 *
 * Why: the Windows ASICamera2.dll talks to ZWO's Cypress CyUSB3 kernel driver, which Wine
 * cannot load. The Linux library talks to the camera through libusb instead.
 *
 * ABI notes:
 *  - Exports use the Windows x64 calling convention (__cdecl is ms_abi under winegcc). The
 *    exported names are ZWO's (ASIOpenCamera, ...); ASICamera2.spec maps them to the bridge_*
 *    functions below.
 *  - Windows "long" is 32-bit, Linux x86-64 "long" is 64-bit. Every long in the API is
 *    converted here: ASI_CAMERA_INFO.MaxHeight/MaxWidth, ASI_CONTROL_CAPS.Max/Min/Default,
 *    control values, buffer sizes and trigger delays/durations.
 *  - All other structs (ASI_ID, ASI_SUPPORTED_MODE, ASI_DATE_TIME, ASI_GPS_DATA) contain
 *    only int/double/char/enum fields and have identical layouts on both platforms.
 *  - The Windows-side structs keep the SDK's field names, because they mirror its layout.
 *
 * Set ASI_BRIDGE_TRACE=1 to log every call to stderr.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <winnls.h>
#include "ASICamera2.h" /* ZWO SDK 1.42 header, compiled with Linux (LP64) type sizes */

/* ---- Windows-side struct layouts (long = 32 bit) ------------------------------------ */
struct win_asi_camera_info
{
    char Name[ 64 ];
    int CameraID;
    int32_t MaxHeight;
    int32_t MaxWidth;
    int IsColorCam;
    int BayerPattern;
    int SupportedBins[ 16 ];
    int SupportedVideoFormat[ 8 ];
    double PixelSize;
    int MechanicalShutter;
    int ST4Port;
    int IsCoolerCam;
    int IsUSB3Host;
    int IsUSB3Camera;
    float ElecPerADU;
    int BitDepth;
    int IsTriggerCam;
    char Unused[ 16 ];
};

struct win_asi_control_caps
{
    char Name[ 64 ];
    char Description[ 128 ];
    int32_t MaxValue;
    int32_t MinValue;
    int32_t DefaultValue;
    int IsAutoSupported;
    int IsWritable;
    int ControlType;
    char Unused[ 32 ];
};

_Static_assert( sizeof( struct win_asi_camera_info ) == 240, "Windows ASI_CAMERA_INFO must be 240 bytes" );
_Static_assert( sizeof( struct win_asi_control_caps ) == 248, "Windows ASI_CONTROL_CAPS must be 248 bytes" );
_Static_assert( sizeof( ASI_ID ) == 8, "ASI_ID must be 8 bytes" );
_Static_assert( sizeof( ASI_GPS_DATA ) == 184, "ASI_GPS_DATA layout differs" );
_Static_assert( sizeof( ASI_SUPPORTED_MODE ) == 64, "ASI_SUPPORTED_MODE layout differs" );

/* Wine extension exported by kernel32: convert a Windows path to a Unix path. */
extern char* CDECL wine_get_unix_file_name( LPCWSTR a_dosPath );

/* ---- helpers ------------------------------------------------------------------------- */
static int trace_enabled = -1; /* -1: not read from ASI_BRIDGE_TRACE yet */

static void trace( const char* a_format, ... )
{
    va_list args;
    if( trace_enabled < 0 )
    {
        const char* setting = getenv( "ASI_BRIDGE_TRACE" );
        trace_enabled = setting && *setting && *setting != '0';
    }

    if( !trace_enabled )
    {
        return;
    }

    va_start( args, a_format );
    fputs( "asi-bridge: ", stderr );
    vfprintf( stderr, a_format, args );
    fputc( '\n', stderr );
    va_end( args );
}

static int32_t clamp_to_int32( long a_value )
{
    if( a_value > INT32_MAX )
    {
        return INT32_MAX;
    }

    if( a_value < INT32_MIN )
    {
        return INT32_MIN;
    }

    return ( int32_t ) a_value;
}

static void camera_info_to_win( const ASI_CAMERA_INFO* a_source, struct win_asi_camera_info* a_target )
{
    memcpy( a_target->Name, a_source->Name, sizeof( a_target->Name ) );
    a_target->CameraID = a_source->CameraID;
    a_target->MaxHeight = clamp_to_int32( a_source->MaxHeight );
    a_target->MaxWidth = clamp_to_int32( a_source->MaxWidth );
    a_target->IsColorCam = a_source->IsColorCam;
    a_target->BayerPattern = a_source->BayerPattern;
    memcpy( a_target->SupportedBins, a_source->SupportedBins, sizeof( a_target->SupportedBins ) );
    memcpy( a_target->SupportedVideoFormat, a_source->SupportedVideoFormat, sizeof( a_target->SupportedVideoFormat ) );
    a_target->PixelSize = a_source->PixelSize;
    a_target->MechanicalShutter = a_source->MechanicalShutter;
    a_target->ST4Port = a_source->ST4Port;
    a_target->IsCoolerCam = a_source->IsCoolerCam;
    a_target->IsUSB3Host = a_source->IsUSB3Host;
    a_target->IsUSB3Camera = a_source->IsUSB3Camera;
    a_target->ElecPerADU = a_source->ElecPerADU;
    a_target->BitDepth = a_source->BitDepth;
    a_target->IsTriggerCam = a_source->IsTriggerCam;
    memcpy( a_target->Unused, a_source->Unused, sizeof( a_target->Unused ) );
}

/* ---- camera discovery ------------------------------------------------------------------ */
int __cdecl bridge_get_num_of_connected_cameras( void )
{
    int count = ASIGetNumOfConnectedCameras();
    trace( "GetNumOfConnectedCameras -> %d", count );
    return count;
}

int __cdecl bridge_get_product_ids( int* a_productIds )
{
    int count = ASIGetProductIDs( a_productIds );
    trace( "GetProductIDs -> %d", count );
    return count;
}

int __cdecl bridge_camera_check( int a_vendorId, int a_productId )
{
    return ASICameraCheck( a_vendorId, a_productId );
}

int __cdecl bridge_get_camera_property( struct win_asi_camera_info* a_info, int a_index )
{
    ASI_CAMERA_INFO linuxInfo;
    int result;
    memset( &linuxInfo, 0, sizeof( linuxInfo ) );
    result = ASIGetCameraProperty( &linuxInfo, a_index );
    if( a_info )
    {
        memset( a_info, 0, sizeof( *a_info ) );
        if( result == ASI_SUCCESS )
        {
            camera_info_to_win( &linuxInfo, a_info );
        }
    }

    trace( "GetCameraProperty(index %d) -> %d '%s' id=%d %ldx%ld", a_index, result, linuxInfo.Name, linuxInfo.CameraID,
           linuxInfo.MaxWidth, linuxInfo.MaxHeight );
    return result;
}

int __cdecl bridge_get_camera_property_by_id( int a_cameraId, struct win_asi_camera_info* a_info )
{
    ASI_CAMERA_INFO linuxInfo;
    int result;
    memset( &linuxInfo, 0, sizeof( linuxInfo ) );
    result = ASIGetCameraPropertyByID( a_cameraId, &linuxInfo );
    if( a_info )
    {
        memset( a_info, 0, sizeof( *a_info ) );
        if( result == ASI_SUCCESS )
        {
            camera_info_to_win( &linuxInfo, a_info );
        }
    }

    trace( "GetCameraPropertyByID(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_open_camera( int a_cameraId )
{
    int result = ASIOpenCamera( a_cameraId );
    trace( "OpenCamera(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_init_camera( int a_cameraId )
{
    int result = ASIInitCamera( a_cameraId );
    trace( "InitCamera(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_close_camera( int a_cameraId )
{
    int result = ASICloseCamera( a_cameraId );
    trace( "CloseCamera(%d) -> %d", a_cameraId, result );
    return result;
}

/* ---- controls -------------------------------------------------------------------------- */
int __cdecl bridge_get_num_of_controls( int a_cameraId, int* a_count )
{
    int result = ASIGetNumOfControls( a_cameraId, a_count );
    trace( "GetNumOfControls(%d) -> %d (%d)", a_cameraId, result, a_count ? *a_count : -1 );
    return result;
}

int __cdecl bridge_get_control_caps( int a_cameraId, int a_index, struct win_asi_control_caps* a_caps )
{
    ASI_CONTROL_CAPS linuxCaps;
    int result;
    memset( &linuxCaps, 0, sizeof( linuxCaps ) );
    result = ASIGetControlCaps( a_cameraId, a_index, &linuxCaps );
    if( a_caps )
    {
        memset( a_caps, 0, sizeof( *a_caps ) );
        if( result == ASI_SUCCESS )
        {
            memcpy( a_caps->Name, linuxCaps.Name, sizeof( a_caps->Name ) );
            memcpy( a_caps->Description, linuxCaps.Description, sizeof( a_caps->Description ) );
            a_caps->MaxValue = clamp_to_int32( linuxCaps.MaxValue );
            a_caps->MinValue = clamp_to_int32( linuxCaps.MinValue );
            a_caps->DefaultValue = clamp_to_int32( linuxCaps.DefaultValue );
            a_caps->IsAutoSupported = linuxCaps.IsAutoSupported;
            a_caps->IsWritable = linuxCaps.IsWritable;
            a_caps->ControlType = linuxCaps.ControlType;
            memcpy( a_caps->Unused, linuxCaps.Unused, sizeof( a_caps->Unused ) );
        }
    }

    trace( "GetControlCaps(%d,%d) -> %d '%s' [%ld..%ld] def %ld", a_cameraId, a_index, result, linuxCaps.Name,
           linuxCaps.MinValue, linuxCaps.MaxValue, linuxCaps.DefaultValue );
    return result;
}

int __cdecl bridge_get_control_value( int a_cameraId, int a_type, int32_t* a_value, int* a_isAuto )
{
    long value = 0;
    ASI_BOOL isAuto = ASI_FALSE;
    int result = ASIGetControlValue( a_cameraId, a_type, &value, &isAuto );
    if( a_value )
    {
        *a_value = clamp_to_int32( value );
    }

    if( a_isAuto )
    {
        *a_isAuto = isAuto;
    }

    trace( "GetControlValue(%d,type %d) -> %d value %ld auto %d", a_cameraId, a_type, result, value, isAuto );
    return result;
}

int __cdecl bridge_set_control_value( int a_cameraId, int a_type, int32_t a_value, int a_isAuto )
{
    int result = ASISetControlValue( a_cameraId, a_type, ( long ) a_value, a_isAuto );
    trace( "SetControlValue(%d,type %d,%d,auto %d) -> %d", a_cameraId, a_type, a_value, a_isAuto, result );
    return result;
}

/* ---- ROI / format ---------------------------------------------------------------------- */
int __cdecl bridge_set_roi_format( int a_cameraId, int a_width, int a_height, int a_bin, int a_type )
{
    int result = ASISetROIFormat( a_cameraId, a_width, a_height, a_bin, a_type );
    trace( "SetROIFormat(%d,%dx%d,bin %d,type %d) -> %d", a_cameraId, a_width, a_height, a_bin, a_type, result );
    return result;
}

int __cdecl bridge_get_roi_format( int a_cameraId, int* a_width, int* a_height, int* a_bin, int* a_type )
{
    int result = ASIGetROIFormat( a_cameraId, a_width, a_height, a_bin, ( ASI_IMG_TYPE* ) a_type );
    trace( "GetROIFormat(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_set_start_pos( int a_cameraId, int a_x, int a_y )
{
    return ASISetStartPos( a_cameraId, a_x, a_y );
}

int __cdecl bridge_get_start_pos( int a_cameraId, int* a_x, int* a_y )
{
    return ASIGetStartPos( a_cameraId, a_x, a_y );
}

int __cdecl bridge_get_dropped_frames( int a_cameraId, int* a_count )
{
    return ASIGetDroppedFrames( a_cameraId, a_count );
}

/* ---- dark subtraction (path conversion) --------------------------------------------------- */
int __cdecl bridge_enable_dark_subtract( int a_cameraId, const char* a_windowsPath )
{
    WCHAR widePath[ MAX_PATH * 2 ];
    char* unixPath = NULL;
    int result;
    /* Note: older SDK headers (and programs built with them) pass a third ASI_BOOL* argument. The real
       1.41/1.42 DLL ignores it, so this bridge does not touch it either. */
    if( !a_windowsPath )
    {
        return ASI_ERROR_INVALID_PATH;
    }

    if( MultiByteToWideChar( CP_ACP, 0, a_windowsPath, -1, widePath, ( int ) ( sizeof( widePath ) / sizeof( widePath[ 0 ] ) ) ) )
    {
        unixPath = wine_get_unix_file_name( widePath );
    }

    result = ASIEnableDarkSubtract( a_cameraId, unixPath ? unixPath : ( char* ) a_windowsPath );
    trace( "EnableDarkSubtract(%d,'%s' -> '%s') -> %d", a_cameraId, a_windowsPath, unixPath ? unixPath : "(unconverted)",
           result );
    if( unixPath )
    {
        HeapFree( GetProcessHeap(), 0, unixPath );
    }

    return result;
}

int __cdecl bridge_disable_dark_subtract( int a_cameraId )
{
    return ASIDisableDarkSubtract( a_cameraId );
}

/* ---- video mode ---------------------------------------------------------------------- */
int __cdecl bridge_start_video_capture( int a_cameraId )
{
    int result = ASIStartVideoCapture( a_cameraId );
    trace( "StartVideoCapture(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_stop_video_capture( int a_cameraId )
{
    int result = ASIStopVideoCapture( a_cameraId );
    trace( "StopVideoCapture(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_get_video_data( int a_cameraId, unsigned char* a_buffer, int32_t a_size, int a_waitMilliseconds )
{
    int result = ASIGetVideoData( a_cameraId, a_buffer, ( long ) a_size, a_waitMilliseconds );
    if( result != ASI_SUCCESS )
    {
        trace( "GetVideoData(%d,%d bytes,%d ms) -> %d", a_cameraId, a_size, a_waitMilliseconds, result );
    }

    return result;
}

int __cdecl bridge_get_video_data_gps( int a_cameraId, unsigned char* a_buffer, int32_t a_size, int a_waitMilliseconds,
                                       ASI_GPS_DATA* a_gps )
{
    return ASIGetVideoDataGPS( a_cameraId, a_buffer, ( long ) a_size, a_waitMilliseconds, a_gps );
}

/* ---- guiding ------------------------------------------------------------------------- */
int __cdecl bridge_pulse_guide_on( int a_cameraId, int a_direction )
{
    trace( "PulseGuideOn(%d,%d)", a_cameraId, a_direction );
    return ASIPulseGuideOn( a_cameraId, a_direction );
}

int __cdecl bridge_pulse_guide_off( int a_cameraId, int a_direction )
{
    trace( "PulseGuideOff(%d,%d)", a_cameraId, a_direction );
    return ASIPulseGuideOff( a_cameraId, a_direction );
}

/* ---- snapshot (long exposure) mode ---------------------------------------------------- */
int __cdecl bridge_start_exposure( int a_cameraId, int a_isDark )
{
    int result = ASIStartExposure( a_cameraId, a_isDark );
    trace( "StartExposure(%d,dark %d) -> %d", a_cameraId, a_isDark, result );
    return result;
}

int __cdecl bridge_stop_exposure( int a_cameraId )
{
    int result = ASIStopExposure( a_cameraId );
    trace( "StopExposure(%d) -> %d", a_cameraId, result );
    return result;
}

int __cdecl bridge_get_exp_status( int a_cameraId, int* a_status )
{
    return ASIGetExpStatus( a_cameraId, ( ASI_EXPOSURE_STATUS* ) a_status );
}

int __cdecl bridge_get_data_after_exp( int a_cameraId, unsigned char* a_buffer, int32_t a_size )
{
    int result = ASIGetDataAfterExp( a_cameraId, a_buffer, ( long ) a_size );
    trace( "GetDataAfterExp(%d,%d bytes) -> %d", a_cameraId, a_size, result );
    return result;
}

int __cdecl bridge_get_data_after_exp_gps( int a_cameraId, unsigned char* a_buffer, int32_t a_size, ASI_GPS_DATA* a_gps )
{
    int result = ASIGetDataAfterExpGPS( a_cameraId, a_buffer, ( long ) a_size, a_gps );
    trace( "GetDataAfterExpGPS(%d,%d bytes) -> %d", a_cameraId, a_size, result );
    return result;
}

/* ---- identification / misc ------------------------------------------------------------ */
int __cdecl bridge_get_id( int a_cameraId, ASI_ID* a_id )
{
    return ASIGetID( a_cameraId, a_id );
}

int __cdecl bridge_set_id( int a_cameraId, ASI_ID a_newId )
{
    trace( "SetID(%d)", a_cameraId );
    return ASISetID( a_cameraId, a_newId );
}

int __cdecl bridge_get_serial_number( int a_cameraId, ASI_SN* a_serialNumber )
{
    return ASIGetSerialNumber( a_cameraId, a_serialNumber );
}

int __cdecl bridge_get_gain_offset( int a_cameraId, int* a_highestDrOffset, int* a_unityGainOffset, int* a_gainLowestRn,
                                    int* a_offsetLowestRn )
{
    return ASIGetGainOffset( a_cameraId, a_highestDrOffset, a_unityGainOffset, a_gainLowestRn, a_offsetLowestRn );
}

int __cdecl bridge_get_lmh_gain_offset( int a_cameraId, int* a_lowGain, int* a_mediumGain, int* a_highGain,
                                        int* a_highOffset )
{
    return ASIGetLMHGainOffset( a_cameraId, a_lowGain, a_mediumGain, a_highGain, a_highOffset );
}

char* __cdecl bridge_get_sdk_version( void )
{
    char* version = ASIGetSDKVersion();
    trace( "GetSDKVersion -> %s", version ? version : "(null)" );
    return version;
}

int __cdecl bridge_get_camera_support_mode( int a_cameraId, ASI_SUPPORTED_MODE* a_modes )
{
    return ASIGetCameraSupportMode( a_cameraId, a_modes );
}

int __cdecl bridge_get_camera_mode( int a_cameraId, int* a_mode )
{
    return ASIGetCameraMode( a_cameraId, ( ASI_CAMERA_MODE* ) a_mode );
}

int __cdecl bridge_set_camera_mode( int a_cameraId, int a_mode )
{
    return ASISetCameraMode( a_cameraId, a_mode );
}

int __cdecl bridge_send_soft_trigger( int a_cameraId, int a_start )
{
    return ASISendSoftTrigger( a_cameraId, a_start );
}

int __cdecl bridge_set_trigger_output_io_conf( int a_cameraId, int a_pin, int a_pinHigh, int32_t a_delay,
                                               int32_t a_duration )
{
    return ASISetTriggerOutputIOConf( a_cameraId, a_pin, a_pinHigh, ( long ) a_delay, ( long ) a_duration );
}

int __cdecl bridge_get_trigger_output_io_conf( int a_cameraId, int a_pin, int* a_pinHigh, int32_t* a_delay,
                                               int32_t* a_duration )
{
    long delay = 0;
    long duration = 0;
    ASI_BOOL pinHigh = ASI_FALSE;
    int result = ASIGetTriggerOutputIOConf( a_cameraId, a_pin, &pinHigh, &delay, &duration );
    if( a_pinHigh )
    {
        *a_pinHigh = pinHigh;
    }

    if( a_delay )
    {
        *a_delay = clamp_to_int32( delay );
    }

    if( a_duration )
    {
        *a_duration = clamp_to_int32( duration );
    }

    return result;
}

int __cdecl bridge_gps_get_data( int a_cameraId, ASI_GPS_DATA* a_start, ASI_GPS_DATA* a_end )
{
    return ASIGPSGetData( a_cameraId, a_start, a_end );
}
