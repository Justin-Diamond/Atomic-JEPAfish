# Build locally on Windows
Keep the extracted folders together. Use a short path, such as C:\Atom, and install Python 3.11 or newer and PowerShell 7. Run these from the extracted root.

    pwsh -NoProfile -File build/bootstrap.ps1
    pwsh -NoProfile -File build/voice-build.ps1
    python build/package.py

The first command downloads Arduino CLI 1.6.1, Arduino-ESP32 3.3.6, M5Unified 0.3.1 and M5GFX 0.3.1 under build/.build. Allow several GB of free space. The second builds without flashing and writes the verified app, bootloader, partition table and speech model into one 8 MiB image in build/voice-output. Only the complete image contains the speech data. Move both that file and verification.json together if replacing the package's prebuilt pair.

The last command makes the standalone control preview and the kit ZIP in `dist/`. The packager reads only the listed source and output files. It excludes device backups and local toolchains. Run `pwsh -NoProfile -File tests/check-install.ps1` after packaging to simulate installation with a test double. This test does not access real serial ports.

Third-party notices are in notices/ and JEPAfishVoice/. ESP-SR 2.3.0 ships with the pinned ESP32 package. Only Espressif hardware is targeted. The installed ESP32 board support package provides the remaining source and toolchain dependencies. See [Arduino-ESP32 3.3.6](https://github.com/espressif/arduino-esp32/tree/3.3.6) and [ESP-SR](https://github.com/espressif/esp-sr).
