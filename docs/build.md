# Build and test Timetable 2.2

Run these commands from the repository root on Linux. The browser and Android versions have separate planners. Changes to shared interface behavior should be tested on both.

## Browser

Open `web/Timetable.html` in a current browser. It includes its own CSS, scripts, icons and fonts. No development server is required. Use a fresh browser profile to check the first launch.

## Windows

Use Zig 0.13.0, Bash, GNU Make, curl, unzip, tar, bzip2 and GNU coreutils. The dependency script downloads nlohmann/json 3.11.3, the x86 WebView2 loader and SDK 1.0.2903.40, and Mbed TLS 3.6.8. It checks the downloaded files against their recorded hashes and builds the static TLS libraries locally.

```sh
bash scripts/dependencies.sh windows
bash scripts/windows.sh
```

If NSIS is installed, the script also creates a per-user installer with a Start menu shortcut. The portable outputs are `build/Timetable-2.2.exe` and `build/Timetable-2.2.html`. The Windows resource script embeds the browser planner and WebView2 loader. The application creates its browser connection code on the device.

## Android

The build script downloads and verifies ZXing Core 3.5.3. Set ZXING to an existing JAR path for an offline build. Use Python 3, JDK 17, Android SDK Platform 35, Android SDK Build Tools 35.0.0 and zip. Set `ANDROID_HOME` to the SDK folder. Use your own development keystore and a separate private file containing its password, both outside the repository.

```sh
export ANDROID_HOME="$HOME/Android/Sdk"
export KEYSTORE="$HOME/.android/timetable-dev.p12"
export KEY_PASSWORD_FILE="$HOME/.android/timetable-dev.pass"
bash android/build.sh
```

The script builds, signs and checks `android/out/Timetable.apk`. The application ID is `com.timetable.school` and the version code is 220. A build signed with a different key cannot update the official app in place. Use an emulator or a separate test device.

## Check the official release

Run the first command to check the empty starter and widget registration. To compare the published binaries with this source, download both assets from v2.2 into the same directory and pass that directory to the second command.

```sh
python3 tests/check_release.py
python3 tests/check_release.py /path/to/release-files
```

The Android build runs `pack.py` to separate optional offline tools and extra fonts from the startup page. The Windows host serves the same optional resources on demand. The check reconstructs the Android page and verifies it against the original. Local builds made with your own signing certificate will have different file hashes.

## Run the tests

Use Python 3.10 or later and Playwright. Set `TIMETABLE_CHROME` if you already have a compatible Chromium executable.

```sh
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install playwright
python3 -m playwright install chromium
python3 tests/smoke.py
```

For integration tests, also install g++, the OpenSSL and libcurl development packages, a Java 17 or newer runtime and the common build tools listed above.

```sh
bash scripts/dependencies.sh test
bash scripts/integration.sh
```

The test build uses the same C++ sync and planner handlers with loopback sockets, plus the Android Java sync classes in a JVM. It checks code comparison, discovery and manual addresses, recovery after a restart, conflict handling, and browser and widget behavior. The tests use disposable profiles and simulated WebView bridges. Real devices are still needed to check hotspot restrictions, Android background behavior and Windows notifications.

## Repository boundaries

Build outputs go in `build/` and `android/out/`. Downloaded dependencies go in `sdk/`. Keep those folders, signing keys, pairing files and actual timetable exports out of commits. The separately deployed internet relay is not needed for local development or direct Wi-Fi sync.

Third-party components retain their own [notices](Third-party-notices.txt). The HTML files also include the notices for the embedded styles, fonts and icons.
