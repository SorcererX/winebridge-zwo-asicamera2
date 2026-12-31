// Exercises ASICamera2.dll through P/Invoke the way Windows programs declare it (long -> int).
// Usage: asitest.exe [list|open|abi|snap <exposure_us>]
//
// The structs and P/Invoke declarations mirror ZWO's SDK, so they keep its names.

using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

static class AsiTest
{
    [ StructLayout( LayoutKind.Sequential, CharSet = CharSet.Ansi ) ]
    private struct ASI_CAMERA_INFO
    {
        [ MarshalAs( UnmanagedType.ByValTStr, SizeConst = 64 ) ]
        public string Name;
        public int CameraID;
        public int MaxHeight;
        public int MaxWidth;
        public int IsColorCam;
        public int BayerPattern;
        [ MarshalAs( UnmanagedType.ByValArray, SizeConst = 16 ) ]
        public int[ ] SupportedBins;
        [ MarshalAs( UnmanagedType.ByValArray, SizeConst = 8 ) ]
        public int[ ] SupportedVideoFormat;
        public double PixelSize;
        public int MechanicalShutter;
        public int ST4Port;
        public int IsCoolerCam;
        public int IsUSB3Host;
        public int IsUSB3Camera;
        public float ElecPerADU;
        public int BitDepth;
        public int IsTriggerCam;
        [ MarshalAs( UnmanagedType.ByValArray, SizeConst = 16 ) ]
        public byte[ ] Unused;
    }

    [ StructLayout( LayoutKind.Sequential, CharSet = CharSet.Ansi ) ]
    private struct ASI_CONTROL_CAPS
    {
        [ MarshalAs( UnmanagedType.ByValTStr, SizeConst = 64 ) ]
        public string Name;
        [ MarshalAs( UnmanagedType.ByValTStr, SizeConst = 128 ) ]
        public string Description;
        public int MaxValue;
        public int MinValue;
        public int DefaultValue;
        public int IsAutoSupported;
        public int IsWritable;
        public int ControlType;
        [ MarshalAs( UnmanagedType.ByValArray, SizeConst = 32 ) ]
        public byte[ ] Unused;
    }

    [ StructLayout( LayoutKind.Sequential ) ]
    private struct ASI_ID
    {
        public ulong id;
    }

    private const string sm_dll = "ASICamera2.dll";

    // ASI_CONTROL_TYPE and ASI_IMG_TYPE values used here.
    private const int sm_controlExposure = 1;
    private const int sm_controlOffset = 5;
    private const int sm_controlTemperature = 8;
    private const int sm_controlTargetTemperature = 16;
    private const int sm_imageRaw16 = 2;
    private const int sm_exposureWorking = 1;
    private const int sm_exposureSuccess = 2;

    [ DllImport( sm_dll ) ]
    private static extern int ASIGetNumOfConnectedCameras();
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetCameraProperty( ref ASI_CAMERA_INFO a_info, int a_index );
    [ DllImport( sm_dll ) ]
    private static extern int ASIOpenCamera( int a_cameraId );
    [ DllImport( sm_dll ) ]
    private static extern int ASIInitCamera( int a_cameraId );
    [ DllImport( sm_dll ) ]
    private static extern int ASICloseCamera( int a_cameraId );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetNumOfControls( int a_cameraId, ref int a_count );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetControlCaps( int a_cameraId, int a_index, ref ASI_CONTROL_CAPS a_caps );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetControlValue( int a_cameraId, int a_type, ref int a_value, ref int a_isAuto );
    [ DllImport( sm_dll ) ]
    private static extern int ASISetControlValue( int a_cameraId, int a_type, int a_value, int a_isAuto );
    [ DllImport( sm_dll ) ]
    private static extern int ASISetROIFormat( int a_cameraId, int a_width, int a_height, int a_bin, int a_type );
    [ DllImport( sm_dll ) ]
    private static extern int ASIStartExposure( int a_cameraId, int a_isDark );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetExpStatus( int a_cameraId, ref int a_status );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetDataAfterExp( int a_cameraId, IntPtr a_buffer, int a_size );
    [ DllImport( sm_dll ) ]
    private static extern IntPtr ASIGetSDKVersion();
    [ DllImport( sm_dll, CharSet = CharSet.Ansi ) ]
    private static extern int ASIEnableDarkSubtract( int a_cameraId, string a_path, ref int a_working ); // older SDK's 3-argument form
    [ DllImport( sm_dll ) ]
    private static extern int ASISetID( int a_cameraId, ASI_ID a_newId );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetSerialNumber( int a_cameraId, ref ASI_ID a_serialNumber );
    [ DllImport( sm_dll ) ]
    private static extern int ASIGetTriggerOutputIOConf( int a_cameraId, int a_pin, ref int a_pinHigh, ref int a_delay, ref int a_duration );
    [ DllImport( sm_dll ) ]
    private static extern int ASISetTriggerOutputIOConf( int a_cameraId, int a_pin, int a_pinHigh, int a_delay, int a_duration );

    private static int m_failures = 0;

    private static void check( string a_what, long a_got, long a_want )
    {
        bool passed = a_got == a_want;
        if( !passed )
        {
            m_failures++;
        }

        Console.WriteLine( ( passed ? "  PASS " : "  FAIL " ) + a_what + ": got " + a_got + ", want " + a_want );
    }

    // Checks that values survive the Windows (32-bit long) <-> Linux (64-bit long) conversion.
    private static int runAbiChecks( int a_cameraId )
    {
        int value = 0;
        int isAuto = 0;
        ASISetControlValue( a_cameraId, sm_controlExposure, 2000000000, 0 );
        ASIGetControlValue( a_cameraId, sm_controlExposure, ref value, ref isAuto );
        check( "exposure 2e9 us round trip", value, 2000000000 );
        ASISetControlValue( a_cameraId, sm_controlOffset, -12, 0 );
        ASIGetControlValue( a_cameraId, sm_controlOffset, ref value, ref isAuto );
        check( "negative offset round trip", value, -12 );
        ASISetControlValue( a_cameraId, sm_controlTargetTemperature, -25, 0 );
        ASIGetControlValue( a_cameraId, sm_controlTargetTemperature, ref value, ref isAuto );
        check( "negative target temp round trip", value, -25 );
        ASIGetControlValue( a_cameraId, sm_controlTemperature, ref value, ref isAuto );
        check( "negative temperature read (x10)", value, -153 );

        var caps = new ASI_CONTROL_CAPS();
        ASIGetControlCaps( a_cameraId, 0, ref caps );
        check( "exposure caps max", caps.MaxValue, 2000000000 );
        check( "exposure caps min", caps.MinValue, 32 );
        ASIGetControlCaps( a_cameraId, 2, ref caps );
        check( "offset caps min (negative)", caps.MinValue, -50 );
        check( "offset caps default (negative)", caps.DefaultValue, -7 );
        check( "offset caps writable", caps.IsWritable, 1 );
        check( "offset caps control type", caps.ControlType, sm_controlOffset );

        int working = 7;
        check( "EnableDarkSubtract result", ASIEnableDarkSubtract( a_cameraId, @"C:\users\Public\Pictures\dark frame.bmp", ref working ), 0 );
        check( "3rd dark arg untouched", working, 7 );

        var newId = new ASI_ID { id = BitConverter.ToUInt64( Encoding.ASCII.GetBytes( "ABCDEFGH" ), 0 ) };
        check( "SetID by value", ASISetID( a_cameraId, newId ), 0 );
        var serialNumber = new ASI_ID();
        ASIGetSerialNumber( a_cameraId, ref serialNumber );
        check( "serial number bytes", ( long ) serialNumber.id, unchecked( ( long ) 0xf0debc9a78563412UL ) );

        int pinHigh = 0;
        int delay = 0;
        int duration = 0;
        ASIGetTriggerOutputIOConf( a_cameraId, 0, ref pinHigh, ref delay, ref duration );
        check( "trigger delay", delay, 123456 );
        check( "trigger duration", duration, 2000000000 );
        check( "trigger high", pinHigh, 1 );
        ASISetTriggerOutputIOConf( a_cameraId, 0, 1, -5, 77 );

        Console.WriteLine( m_failures == 0 ? "ABI checks: all passed" : "ABI checks: " + m_failures + " FAILED" );
        return m_failures;
    }

    private static void listCameras( int a_count )
    {
        for( int i = 0; i < a_count; i++ )
        {
            var info = new ASI_CAMERA_INFO();
            int result = ASIGetCameraProperty( ref info, i );
            string bins = string.Join( ",", Array.ConvertAll( Array.FindAll( info.SupportedBins, a_bin => a_bin != 0 ), a_bin => a_bin.ToString() ) );
            Console.WriteLine( string.Format( "  [{0}] r={1} '{2}' ID={3} {4}x{5} color={6} bayer={7} pixel={8}um bits={9} cooler={10} st4={11} usb3cam={12} usb3host={13} e/ADU={14} bins={15}",
                                              i, result, info.Name, info.CameraID, info.MaxWidth, info.MaxHeight, info.IsColorCam, info.BayerPattern, info.PixelSize, info.BitDepth,
                                              info.IsCoolerCam, info.ST4Port, info.IsUSB3Camera, info.IsUSB3Host, info.ElecPerADU, bins ) );
        }
    }

    private static void listControls( int a_cameraId )
    {
        int controlCount = 0;
        ASIGetNumOfControls( a_cameraId, ref controlCount );
        Console.WriteLine( "Controls: " + controlCount );
        for( int i = 0; i < controlCount; i++ )
        {
            var caps = new ASI_CONTROL_CAPS();
            ASIGetControlCaps( a_cameraId, i, ref caps );
            int value = 0;
            int isAuto = 0;
            ASIGetControlValue( a_cameraId, caps.ControlType, ref value, ref isAuto );
            Console.WriteLine( string.Format( "  {0,-22} type={1,2} range [{2}..{3}] default {4} value {5}{6}", caps.Name, caps.ControlType, caps.MinValue, caps.MaxValue,
                                              caps.DefaultValue, value, isAuto != 0 ? " (auto)" : "" ) );
        }
    }

    // Takes one bin-2 RAW16 exposure and prints statistics of a sample of its pixels.
    private static void takeSnapshot( int a_cameraId, ASI_CAMERA_INFO a_info, int a_exposureMicroseconds )
    {
        int width = a_info.MaxWidth / 2;
        int height = a_info.MaxHeight / 2;
        width -= width % 8;
        height -= height % 2;
        Console.WriteLine( "SetROIFormat bin2 RAW16 " + width + "x" + height + " -> " + ASISetROIFormat( a_cameraId, width, height, 2, sm_imageRaw16 ) );
        Console.WriteLine( "Set exposure " + a_exposureMicroseconds + "us -> " + ASISetControlValue( a_cameraId, sm_controlExposure, a_exposureMicroseconds, 0 ) );

        var stopwatch = Stopwatch.StartNew();
        Console.WriteLine( "StartExposure -> " + ASIStartExposure( a_cameraId, 0 ) );
        int status = sm_exposureWorking;
        while( status == sm_exposureWorking && stopwatch.ElapsedMilliseconds < a_exposureMicroseconds / 1000 + 30000 )
        {
            Thread.Sleep( 20 );
            ASIGetExpStatus( a_cameraId, ref status );
        }

        Console.WriteLine( "Exposure status " + status + " after " + stopwatch.ElapsedMilliseconds + " ms (2 = success)" );
        if( status != sm_exposureSuccess )
        {
            return;
        }

        const int sampleStep = 2 * 97; // every 97th pixel
        int size = width * height * 2;
        IntPtr buffer = Marshal.AllocHGlobal( size );
        int result = ASIGetDataAfterExp( a_cameraId, buffer, size );
        long sum = 0;
        ushort minimum = ushort.MaxValue;
        ushort maximum = 0;
        for( int offset = 0; offset < size; offset += sampleStep )
        {
            ushort pixel = ( ushort ) Marshal.ReadInt16( buffer, offset );
            sum += pixel;
            minimum = Math.Min( minimum, pixel );
            maximum = Math.Max( maximum, pixel );
        }

        long sampleCount = size / sampleStep + 1;
        Console.WriteLine( "GetDataAfterExp(" + size + " bytes) -> " + result + ", sampled pixels: min " + minimum + " max " + maximum + " mean " + ( sum / sampleCount ) );
        Marshal.FreeHGlobal( buffer );
    }

    private static int Main( string[ ] a_args )
    {
        string mode = a_args.Length > 0 ? a_args[ 0 ] : "list";
        Console.WriteLine( "Process: " + ( IntPtr.Size * 8 ) + "-bit, SDK version: " + Marshal.PtrToStringAnsi( ASIGetSDKVersion() ) );
        Console.WriteLine( "ASI_CAMERA_INFO marshals to " + Marshal.SizeOf( typeof( ASI_CAMERA_INFO ) ) + " bytes, ASI_CONTROL_CAPS to " + Marshal.SizeOf( typeof( ASI_CONTROL_CAPS ) ) );
        int cameraCount = ASIGetNumOfConnectedCameras();
        Console.WriteLine( "Cameras: " + cameraCount );
        listCameras( cameraCount );
        if( mode == "list" || cameraCount == 0 )
        {
            return 0;
        }

        var firstCamera = new ASI_CAMERA_INFO();
        ASIGetCameraProperty( ref firstCamera, 0 );
        int cameraId = firstCamera.CameraID;
        int openResult = ASIOpenCamera( cameraId );
        Console.WriteLine( "OpenCamera(" + cameraId + ") -> " + openResult );
        if( openResult != 0 )
        {
            return 2;
        }

        Console.WriteLine( "InitCamera -> " + ASIInitCamera( cameraId ) );
        listControls( cameraId );

        if( mode == "abi" )
        {
            int failures = runAbiChecks( cameraId );
            ASICloseCamera( cameraId );
            return failures == 0 ? 0 : 3;
        }

        if( mode == "snap" )
        {
            takeSnapshot( cameraId, firstCamera, a_args.Length > 1 ? int.Parse( a_args[ 1 ] ) : 100000 );
        }

        Console.WriteLine( "CloseCamera -> " + ASICloseCamera( cameraId ) );
        return 0;
    }
}
