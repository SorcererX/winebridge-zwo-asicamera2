# Exports of the Windows ASICamera2.dll (ZWO ASI SDK), implemented by forwarding to
# ZWO's native Linux libASICamera2.so. Windows "long" is 32-bit, hence "long" here.
@ cdecl ASIGetNumOfConnectedCameras() bridge_get_num_of_connected_cameras
@ cdecl ASIGetProductIDs(ptr) bridge_get_product_ids
@ cdecl ASICameraCheck(long long) bridge_camera_check
@ cdecl ASIGetCameraProperty(ptr long) bridge_get_camera_property
@ cdecl ASIGetCameraPropertyByID(long ptr) bridge_get_camera_property_by_id
@ cdecl ASIOpenCamera(long) bridge_open_camera
@ cdecl ASIInitCamera(long) bridge_init_camera
@ cdecl ASICloseCamera(long) bridge_close_camera
@ cdecl ASIGetNumOfControls(long ptr) bridge_get_num_of_controls
@ cdecl ASIGetControlCaps(long long ptr) bridge_get_control_caps
@ cdecl ASIGetControlValue(long long ptr ptr) bridge_get_control_value
@ cdecl ASISetControlValue(long long long long) bridge_set_control_value
@ cdecl ASISetROIFormat(long long long long long) bridge_set_roi_format
@ cdecl ASIGetROIFormat(long ptr ptr ptr ptr) bridge_get_roi_format
@ cdecl ASISetStartPos(long long long) bridge_set_start_pos
@ cdecl ASIGetStartPos(long ptr ptr) bridge_get_start_pos
@ cdecl ASIGetDroppedFrames(long ptr) bridge_get_dropped_frames
@ cdecl ASIEnableDarkSubtract(long str) bridge_enable_dark_subtract
@ cdecl ASIDisableDarkSubtract(long) bridge_disable_dark_subtract
@ cdecl ASIStartVideoCapture(long) bridge_start_video_capture
@ cdecl ASIStopVideoCapture(long) bridge_stop_video_capture
@ cdecl ASIGetVideoData(long ptr long long) bridge_get_video_data
@ cdecl ASIGetVideoDataGPS(long ptr long long ptr) bridge_get_video_data_gps
@ cdecl ASIPulseGuideOn(long long) bridge_pulse_guide_on
@ cdecl ASIPulseGuideOff(long long) bridge_pulse_guide_off
@ cdecl ASIStartExposure(long long) bridge_start_exposure
@ cdecl ASIStopExposure(long) bridge_stop_exposure
@ cdecl ASIGetExpStatus(long ptr) bridge_get_exp_status
@ cdecl ASIGetDataAfterExp(long ptr long) bridge_get_data_after_exp
@ cdecl ASIGetDataAfterExpGPS(long ptr long ptr) bridge_get_data_after_exp_gps
@ cdecl ASIGetID(long ptr) bridge_get_id
@ cdecl ASISetID(long int64) bridge_set_id
@ cdecl ASIGetGainOffset(long ptr ptr ptr ptr) bridge_get_gain_offset
@ cdecl ASIGetLMHGainOffset(long ptr ptr ptr ptr) bridge_get_lmh_gain_offset
@ cdecl ASIGetSDKVersion() bridge_get_sdk_version
@ cdecl ASIGetCameraSupportMode(long ptr) bridge_get_camera_support_mode
@ cdecl ASIGetCameraMode(long ptr) bridge_get_camera_mode
@ cdecl ASISetCameraMode(long long) bridge_set_camera_mode
@ cdecl ASISendSoftTrigger(long long) bridge_send_soft_trigger
@ cdecl ASIGetSerialNumber(long ptr) bridge_get_serial_number
@ cdecl ASISetTriggerOutputIOConf(long long long long long) bridge_set_trigger_output_io_conf
@ cdecl ASIGetTriggerOutputIOConf(long long ptr ptr ptr) bridge_get_trigger_output_io_conf
@ cdecl ASIGPSGetData(long ptr ptr) bridge_gps_get_data
