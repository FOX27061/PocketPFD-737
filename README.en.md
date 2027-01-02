# PocketPFD 737

**English** · [简体中文](README.md)  |  X-Plane 12 · Windows x64 · v4.2.0

Use your phone or tablet as a second display for the **Zibo 737** or **LevelUp 737**. PocketPFD streams the instruments drawn by the aircraft, not a video of your desktop. Scan to pair, then use the EFB, FMC and MCP from your browser. No mobile app is required.

[Download the English installer](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Setup-EN.exe) · [Full English ZIP](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-737-v4.2.0-Win64-EN.zip) · [Offline guide](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Guide.en.html) · [SHA-256](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/SHA256SUMS-EN.txt)

## Start here

1. **Quit X-Plane.** Run `PocketPFD-Setup-EN.exe`, select the folder containing `X-Plane.exe` and click **Install**. To install manually, extract the English ZIP and copy just the `PocketPFD` folder into `Resources\plugins`. The file should be at `Resources\plugins\PocketPFD\win_x64\PocketPFD.xpl`.
2. Launch X-Plane 12, load a supported 737 and power up the instruments. On your PC, open **Plugins → PocketPFD 737 → Connect phone / tablet (QR)**.
3. Connect your device to the same trusted network. Scan the QR code with the device camera and open the link in a browser. The captain’s primary flight display (PFD) and navigation display (ND) appear side by side.
4. Tap a display to request full screen. Tap again for the toolbar, or press and hold on the EFB. The toolbar hides after about three seconds. If the browser blocks full screen, try **Add to Home Screen**.

**Switching languages?** Both editions use the same plugin path. Install one at a time. To switch back, quit the simulator and run the [Chinese installer](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Setup.exe). Reload the browser and scan a fresh code after changing editions. The instrument images retain the aircraft’s own language. To uninstall, exit the simulator and move the PocketPFD folder out of the plugins directory.

## What you can do

| Task | Where to tap |
| --- | --- |
| Choose instruments | **View → Screens**. Pick any of 27 regions, including both pilots’ instruments, upper and lower display units, radios, clocks and standby instruments. |
| Arrange displays | Choose **Layout** to reorder, set columns or flip vertically. The browser remembers each device’s layout separately. |
| Operate the FMC | Select **FMC → L** or **R**. Use the line-select keys beside the CDU and the keypad below it. Each side has 69 keys. **Both CDUs** in View is for comparison, not input. |
| Use the MCP | Tap or drag the flight director, autothrottle and disengage switches. Tap − or + to adjust a knob; hold to repeat. Check the actual indicators and values on the aircraft. |
| Use the EFB | Choose **EFB only**, **PFD + EFB** or **EFB tablet** in a custom layout. Tap native controls, swipe to turn pages or hold for the toolbar. |
| Move the AviTab map | Open **AVITAB → MAP**. Drag to pan, then hold for zoom and **CTR**. Available commands depend on AviTab. Third-party apps do not support arbitrary taps or text entry. |
| Watch from outside | Choose **Live view** in the plugin menu for Chase, Left wing, Right wing, Front or Orbit. Use **Return to cockpit** to go back. |

## Connect by cable

- **Android:** enable USB tethering with a data cable, wait for the Windows network adapter and select **Connect by USB cable (QR)**. No USB debugging or helper is needed.
- **iPhone or cellular iPad:** use Personal Hotspot over USB if your device and carrier support it. Trust your PC when prompted. Windows may require Apple drivers. Use Wi-Fi for a Wi-Fi-only iPad.
- **Android without tethering:** the optional [English USB helper](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Android-USB-EN.exe) uses [Google Platform-Tools](https://developer.android.com/tools/releases/platform-tools). Start sharing in X-Plane. Connect one Android device and authorize USB debugging only on a trusted PC. Select `adb.exe` in the helper, keep its window open and visit the local address it shows. Do not switch devices. Click **OK** to remove forwarding before unplugging, then disable debugging if no longer needed.

USB adapter detection and forwarding arguments were tested in the original release. A physical phone connection has not been verified end to end.

## Image quality and performance

Changed instrument regions are sent as lossless PNG images. Glass reflections, bezels and cockpit perspective are not part of the source. On the tested Zibo standard, Zibo 4K and LevelUp versions, the captain’s PFD was 496 × 498 and the ND 480 × 488 pixels on a 2048 × 2048 texture. Enlarging them cannot create extra detail. Other aircraft builds may differ.

**Capture** offers Auto, 60, 30 or 20 fps caps, not guaranteed rates. Actual refresh depends on X-Plane, changing pixels, network conditions and the device. Try fewer instruments or 30 fps if updates lag. Static regions are not resent continuously.

If an outside camera stops drawing the cockpit, try **Live outside**. Tower, free camera, VR or another camera plugin may stop panel updates. PocketPFD locks input while the image is stale. Use the plugin’s **Live view** or return to the cockpit.

## Pairing and privacy

- Use a trusted private network. The plugin uses an available TCP port from 7371 to 7379 over **unencrypted HTTP**. Never forward the port to the public internet. Allow firewall access only on trusted private networks.
- Typing the LAN address gives **View only** access. Scan the current QR code to control the aircraft. Loopback connections from the PC can control it directly. Keep the QR code and pairing link private.
- If the wrong network adapter appears, use **Next address / refresh**. **Stop sharing** disconnects clients and revokes pairing. Scan again after restarting or resuming sharing.
- The installer and USB helper are **unsigned**. Compare `Get-FileHash .\PocketPFD-Setup-EN.exe -Algorithm SHA256` with the English checksums above. The Chinese release uses a different checksum file.

## Build and test

See [Build instructions](Source/BUILD.md) for Zig 0.14.1, X-Plane SDK 4.3 and test prerequisites. From a Git checkout with `ZIG` and `XPSDK_DIR` set, run these commands at the repository root:

~~~powershell
python tools/build_en.py
python tools/package_en.py
~~~

The English source tree and binaries are built under `build-en`. Packages are written to `dist/en`. The default Chinese build remains unchanged. The English ZIP includes its localized source; you can build that copy directly with `Source/build.py`. GitHub’s automatic source archives are not ready-to-install plugins.

Aircraft files, SDK headers, test images and Android Platform-Tools are not bundled. See [third-party notices](PocketPFD/ThirdParty.txt). Independent project for flight simulation only.
