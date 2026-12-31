/* Lists the ZWO cameras the native Linux SDK sees (without Wine), for comparing with the bridge.
   Build: gcc -I../vendor -o native_count native_count.c -L../vendor -lASICamera2 -Wl,-rpath,'$ORIGIN/../vendor' */
#include <stdio.h>
#include "ASICamera2.h"

int main( void )
{
    int count = ASIGetNumOfConnectedCameras();
    printf( "native: %d cameras (SDK %s)\n", count, ASIGetSDKVersion() );
    for( int i = 0; i < count; i++ )
    {
        ASI_CAMERA_INFO info;
        ASIGetCameraProperty( &info, i );
        printf( "  %s id=%d %ldx%ld\n", info.Name, info.CameraID, info.MaxWidth, info.MaxHeight );
    }

    return 0;
}
