# winebridge-zwo-asicamera2

A Wine builtin `ASICamera2.dll` that lets Windows camera software running in Wine use ZWO ASI cameras. It
forwards every ZWO SDK call to ZWO's native Linux `libASICamera2.so`, which talks to the camera through libusb.

ZWO's Windows DLL can't work under Wine because it talks to the Cypress CyUSB3 kernel driver.

## Layout

| Path | What |
|---|---|
| `asi_bridge.c`, `ASICamera2.spec` | the bridge (43 SDK functions, Windows x64 ABI) |
| `vendor/` | ZWO Linux SDK 1.42 header + x64 library + license (MIT) |
| `build.sh` | builds and installs to `~/.local/lib/winebridge-zwo-asicamera2/x86_64-unix/` |
| `test/asitest.cs` | P/Invoke test using the Windows SDK's declarations: `list`, `open`, `abi`, `snap <us>` |
| `test/mock_asi.c` | fake libASICamera2.so (ASI2600MC Duo) for testing without hardware |

## Using it

Start the Windows program with the install folder on Wine's DLL path and the builtin preferred:

```sh
WINEDLLPATH=$HOME/.local/lib/winebridge-zwo-asicamera2 WINEDLLOVERRIDES=asicamera2=b wine program.exe
```

The program's own `ASICamera2.dll` is left untouched: the override swaps the bridge in only when the program is
started this way, so updates of the program don't break it.

## ABI translation

Windows x64 `long` is 32-bit, but Linux x86-64 `long` is 64-bit. The bridge converts:
- `ASI_CAMERA_INFO.MaxHeight/MaxWidth`
- `ASI_CONTROL_CAPS.MaxValue/MinValue/DefaultValue`
- control values in `ASIGetControlValue` and `ASISetControlValue`
- buffer sizes in `ASIGetVideoData*` and `ASIGetDataAfterExp*`
- trigger delay and duration

Dark-frame paths in `ASIEnableDarkSubtract` are converted from Windows to Unix paths.

## Building

Needs Wine's development tools (`winegcc`, `winebuild`): from the system's Wine packages, or unpacked anywhere and
given as `WINETOOLS=<folder with winegcc>`. Run `./build.sh` (first time: `SDK=/path/to/ASI_linux_mac_SDK_V1.42
./build.sh`). `DEST=` installs elsewhere.

### Another libASICamera2.so

`ASILIB=/path/to/libASICamera2.so` builds the bridge against another library with ZWO's Linux API instead of
ZWO's own, for example one that gets its cameras from elsewhere. Give it its own `DEST`, so both can be installed:

```sh
ASILIB=/path/to/other/libASICamera2.so DEST=$HOME/.local/lib/winebridge-zwo-asicamera2-other ./build.sh
```

## Testing

```sh
cd test
# compile: wine 'C:\windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe' /platform:x64 /out:asitest.exe asitest.cs
# Wine substitutes the builtin only for a DLL file it finds: put the placeholder next to the test
cp ../build/ASICamera2.dll .
# against the real camera:
WINEDLLOVERRIDES=asicamera2=b WINEDLLPATH=$HOME/.local/lib/winebridge-zwo-asicamera2 wine asitest.exe snap 100000
# against the mock: gcc -shared -fPIC -I../vendor -o MOCK/x86_64-unix/libASICamera2.so mock_asi.c,
# copy asicamera2.dll.so next to it, and point WINEDLLPATH=MOCK
```

## Required system setup (root, once)

Opening the camera needs write access to its USB device node, and large frames need a bigger
usbfs buffer:

```sh
printf '%s\n' 'ACTION=="add", ATTR{idVendor}=="03c3", RUN+="/bin/sh -c '"'"'/bin/echo 256 >/sys/module/usbcore/parameters/usbfs_memory_mb'"'"'"' 'SUBSYSTEMS=="usb", ATTR{idVendor}=="03c3", MODE="0666", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/99-zwo-asi.rules
sudo udevadm control --reload && sudo udevadm trigger --attr-match=idVendor=03c3
```

## Wine notes

- The builtin `.so` must be named in lower case (`asicamera2.dll.so`) in `WINEDLLPATH/x86_64-unix/`.
- Without the override, Wine needs a placeholder PE file. `build.sh` still builds one at
  `build/ASICamera2.dll` for programs that can't use the override.
- `libASICamera2.so` is found through the `$ORIGIN` rpath (same folder as the bridge).

## License

The bridge (`asi_bridge.c`, `ASICamera2.spec`, `build.sh`, `test/`) is under the 2-clause BSD license in `LICENSE`.
ZWO's SDK files in `vendor/` are under ZWO's MIT license, `vendor/ZWO-license.txt`.
