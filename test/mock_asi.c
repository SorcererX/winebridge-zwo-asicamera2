/* Mock libASICamera2.so for testing winebridge-zwo-asicamera2 without hardware.
   Pretends to be an ASI2600MC Duo and checks the values it receives (Linux 64-bit longs).
   The exported functions implement ZWO's SDK API, so they keep its names. */
#include <stdio.h>
#include <string.h>
#include "ASICamera2.h"

enum
{
    sensor_width = 6248,
    sensor_height = 4176,
    control_count = 5,
};

static long exposure = 100000;
static long gain = 100;
static long offset = -7;
static long target_temperature = -10;
static long roi_width = sensor_width;
static long roi_height = sensor_height;
static long roi_bin = 1;
static long roi_type = ASI_IMG_RAW8;
static int is_open = 0;

struct mock_control
{
    const char* name;
    ASI_CONTROL_TYPE type;
    long minimum;
    long maximum;
    long default_value;
};

static const struct mock_control controls[ control_count ] = {
    { "Exposure", ASI_EXPOSURE, 32, 2000000000L, 10000 },
    { "Gain", ASI_GAIN, 0, 700, 100 },
    { "Offset", ASI_OFFSET, -50, 300, -7 },
    { "TargetTemp", ASI_TARGET_TEMP, -40, 30, 0 },
    { "Temperature", ASI_TEMPERATURE, -500, 1000, 20 },
};

static void note( const char* a_message )
{
    fprintf( stderr, "mock: %s\n", a_message );
}

/* Fills a frame buffer with a 16-bit ramp, after checking the size the bridge passed through. */
static ASI_ERROR_CODE fill_frame( unsigned char* a_buffer, long a_size )
{
    long needed = roi_width * roi_height * ( roi_type == ASI_IMG_RAW16 ? 2 : 1 );
    char message[ 160 ];
    snprintf( message, sizeof message, "fill buffer: got lBuffSize %ld, need %ld", a_size, needed );
    note( message );
    if( a_size < needed )
    {
        return ASI_ERROR_BUFFER_TOO_SMALL;
    }

    for( long i = 0; i + 1 < needed; i += 2 )
    {
        unsigned short pixel = ( unsigned short ) ( 1000 + ( i / 2 ) % 3000 );
        a_buffer[ i ] = pixel & 0xff;
        a_buffer[ i + 1 ] = pixel >> 8;
    }

    return ASI_SUCCESS;
}

int ASIGetNumOfConnectedCameras( void )
{
    return 1;
}

int ASIGetProductIDs( int* a_productIds )
{
    if( a_productIds )
    {
        a_productIds[ 0 ] = 0x2602;
    }

    return 1;
}

ASI_BOOL ASICameraCheck( int a_vendorId, int a_productId )
{
    return a_vendorId == 0x03c3 && a_productId == 0x2602;
}

ASI_ERROR_CODE ASIGetCameraProperty( ASI_CAMERA_INFO* a_info, int a_index )
{
    if( a_index != 0 )
    {
        return ASI_ERROR_INVALID_INDEX;
    }

    memset( a_info, 0, sizeof( *a_info ) );
    strcpy( a_info->Name, "ZWO ASI2600MC Duo (mock)" );
    a_info->CameraID = 0;
    a_info->MaxHeight = sensor_height;
    a_info->MaxWidth = sensor_width;
    a_info->IsColorCam = ASI_TRUE;
    a_info->BayerPattern = ASI_BAYER_RG;
    a_info->SupportedBins[ 0 ] = 1;
    a_info->SupportedBins[ 1 ] = 2;
    a_info->SupportedBins[ 2 ] = 3;
    a_info->SupportedBins[ 3 ] = 4;
    a_info->SupportedVideoFormat[ 0 ] = ASI_IMG_RAW8;
    a_info->SupportedVideoFormat[ 1 ] = ASI_IMG_RAW16;
    a_info->SupportedVideoFormat[ 2 ] = ASI_IMG_END;
    a_info->PixelSize = 3.76;
    a_info->ST4Port = ASI_TRUE;
    a_info->IsCoolerCam = ASI_TRUE;
    a_info->IsUSB3Host = ASI_TRUE;
    a_info->IsUSB3Camera = ASI_TRUE;
    a_info->ElecPerADU = 0.21f;
    a_info->BitDepth = 16;
    a_info->IsTriggerCam = ASI_FALSE;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetCameraPropertyByID( int a_cameraId, ASI_CAMERA_INFO* a_info )
{
    return ASIGetCameraProperty( a_info, a_cameraId );
}

ASI_ERROR_CODE ASIOpenCamera( int a_cameraId )
{
    if( a_cameraId )
    {
        return ASI_ERROR_INVALID_ID;
    }

    is_open = 1;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIInitCamera( int a_cameraId )
{
    return is_open ? ASI_SUCCESS : ASI_ERROR_CAMERA_CLOSED;
}

ASI_ERROR_CODE ASICloseCamera( int a_cameraId )
{
    is_open = 0;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetNumOfControls( int a_cameraId, int* a_count )
{
    *a_count = control_count;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetControlCaps( int a_cameraId, int a_index, ASI_CONTROL_CAPS* a_caps )
{
    if( a_index < 0 || a_index >= control_count )
    {
        return ASI_ERROR_INVALID_INDEX;
    }

    memset( a_caps, 0, sizeof( *a_caps ) );
    strcpy( a_caps->Name, controls[ a_index ].name );
    strcpy( a_caps->Description, "mock control" );
    a_caps->MinValue = controls[ a_index ].minimum;
    a_caps->MaxValue = controls[ a_index ].maximum;
    a_caps->DefaultValue = controls[ a_index ].default_value;
    a_caps->IsWritable = controls[ a_index ].type != ASI_TEMPERATURE;
    a_caps->ControlType = controls[ a_index ].type;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetControlValue( int a_cameraId, ASI_CONTROL_TYPE a_type, long* a_value, ASI_BOOL* a_isAuto )
{
    *a_isAuto = ASI_FALSE;
    switch( a_type )
    {
        case ASI_EXPOSURE:
            *a_value = exposure;
            break;
        case ASI_GAIN:
            *a_value = gain;
            break;
        case ASI_OFFSET:
            *a_value = offset;
            break;
        case ASI_TARGET_TEMP:
            *a_value = target_temperature;
            break;
        case ASI_TEMPERATURE:
            *a_value = -153; /* -15.3 degrees C */
            break;
        default:
            return ASI_ERROR_INVALID_CONTROL_TYPE;
    }

    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetControlValue( int a_cameraId, ASI_CONTROL_TYPE a_type, long a_value, ASI_BOOL a_isAuto )
{
    char message[ 128 ];
    snprintf( message, sizeof message, "SetControlValue type %d value %ld", a_type, a_value );
    note( message );
    switch( a_type )
    {
        case ASI_EXPOSURE:
            exposure = a_value;
            break;
        case ASI_GAIN:
            gain = a_value;
            break;
        case ASI_OFFSET:
            offset = a_value;
            break;
        case ASI_TARGET_TEMP:
            target_temperature = a_value;
            break;
        default:
            return ASI_ERROR_INVALID_CONTROL_TYPE;
    }

    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetROIFormat( int a_cameraId, int a_width, int a_height, int a_bin, ASI_IMG_TYPE a_type )
{
    roi_width = a_width;
    roi_height = a_height;
    roi_bin = a_bin;
    roi_type = a_type;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetROIFormat( int a_cameraId, int* a_width, int* a_height, int* a_bin, ASI_IMG_TYPE* a_type )
{
    *a_width = roi_width;
    *a_height = roi_height;
    *a_bin = roi_bin;
    *a_type = roi_type;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetStartPos( int a_cameraId, int a_x, int a_y )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetStartPos( int a_cameraId, int* a_x, int* a_y )
{
    *a_x = 0;
    *a_y = 0;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetDroppedFrames( int a_cameraId, int* a_count )
{
    *a_count = 0;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIEnableDarkSubtract( int a_cameraId, char* a_path )
{
    char message[ 600 ];
    snprintf( message, sizeof message, "EnableDarkSubtract path '%s'", a_path );
    note( message );
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIDisableDarkSubtract( int a_cameraId )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIStartVideoCapture( int a_cameraId )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIStopVideoCapture( int a_cameraId )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetVideoData( int a_cameraId, unsigned char* a_buffer, long a_size, int a_waitMilliseconds )
{
    return fill_frame( a_buffer, a_size );
}

ASI_ERROR_CODE ASIGetVideoDataGPS( int a_cameraId, unsigned char* a_buffer, long a_size, int a_waitMilliseconds,
                                   ASI_GPS_DATA* a_gps )
{
    memset( a_gps, 0, sizeof( *a_gps ) );
    a_gps->Latitude = 1.5;
    a_gps->Longitude = 2.5;
    return fill_frame( a_buffer, a_size );
}

ASI_ERROR_CODE ASIPulseGuideOn( int a_cameraId, ASI_GUIDE_DIRECTION a_direction )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIPulseGuideOff( int a_cameraId, ASI_GUIDE_DIRECTION a_direction )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIStartExposure( int a_cameraId, ASI_BOOL a_isDark )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIStopExposure( int a_cameraId )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetExpStatus( int a_cameraId, ASI_EXPOSURE_STATUS* a_status )
{
    *a_status = ASI_EXP_SUCCESS;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetDataAfterExp( int a_cameraId, unsigned char* a_buffer, long a_size )
{
    return fill_frame( a_buffer, a_size );
}

ASI_ERROR_CODE ASIGetDataAfterExpGPS( int a_cameraId, unsigned char* a_buffer, long a_size, ASI_GPS_DATA* a_gps )
{
    memset( a_gps, 0, sizeof( *a_gps ) );
    return fill_frame( a_buffer, a_size );
}

ASI_ERROR_CODE ASIGetID( int a_cameraId, ASI_ID* a_id )
{
    memcpy( a_id->id, "MOCKID01", 8 );
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetID( int a_cameraId, ASI_ID a_newId )
{
    char message[ 64 ];
    snprintf( message, sizeof message, "SetID '%.8s'", ( char* ) a_newId.id );
    note( message );
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetGainOffset( int a_cameraId, int* a_highestDrOffset, int* a_unityGainOffset, int* a_gainLowestRn,
                                 int* a_offsetLowestRn )
{
    *a_highestDrOffset = 30;
    *a_unityGainOffset = 50;
    *a_gainLowestRn = 252;
    *a_offsetLowestRn = 50;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetLMHGainOffset( int a_cameraId, int* a_lowGain, int* a_mediumGain, int* a_highGain, int* a_highOffset )
{
    *a_lowGain = 0;
    *a_mediumGain = 100;
    *a_highGain = 252;
    *a_highOffset = 50;
    return ASI_SUCCESS;
}

char* ASIGetSDKVersion( void )
{
    return "1, 42, 0, 0 (mock)";
}

ASI_ERROR_CODE ASIGetCameraSupportMode( int a_cameraId, ASI_SUPPORTED_MODE* a_modes )
{
    memset( a_modes, 0, sizeof( *a_modes ) );
    a_modes->SupportedCameraMode[ 0 ] = ASI_MODE_NORMAL;
    a_modes->SupportedCameraMode[ 1 ] = ASI_MODE_END;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetCameraMode( int a_cameraId, ASI_CAMERA_MODE* a_mode )
{
    *a_mode = ASI_MODE_NORMAL;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetCameraMode( int a_cameraId, ASI_CAMERA_MODE a_mode )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISendSoftTrigger( int a_cameraId, ASI_BOOL a_start )
{
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetSerialNumber( int a_cameraId, ASI_SN* a_serialNumber )
{
    memcpy( a_serialNumber->id, "\x12\x34\x56\x78\x9a\xbc\xde\xf0", 8 );
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASISetTriggerOutputIOConf( int a_cameraId, ASI_TRIG_OUTPUT_PIN a_pin, ASI_BOOL a_pinHigh, long a_delay,
                                          long a_duration )
{
    char message[ 96 ];
    snprintf( message, sizeof message, "SetTriggerOutputIOConf delay %ld duration %ld", a_delay, a_duration );
    note( message );
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGetTriggerOutputIOConf( int a_cameraId, ASI_TRIG_OUTPUT_PIN a_pin, ASI_BOOL* a_pinHigh, long* a_delay,
                                          long* a_duration )
{
    *a_pinHigh = ASI_TRUE;
    *a_delay = 123456;
    *a_duration = 2000000000L;
    return ASI_SUCCESS;
}

ASI_ERROR_CODE ASIGPSGetData( int a_cameraId, ASI_GPS_DATA* a_start, ASI_GPS_DATA* a_end )
{
    memset( a_start, 0, sizeof( *a_start ) );
    memset( a_end, 0, sizeof( *a_end ) );
    a_start->Altitude = 1234;
    a_end->Altitude = 1234;
    return ASI_SUCCESS;
}
