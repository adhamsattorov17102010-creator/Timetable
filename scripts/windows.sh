#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
root="$PWD"
tls="$root/sdk/tls-win"
cd windows
zig rc ui.rc ../build/Timetable.res
zig c++ -target x86-windows-gnu -std=c++17 -I. -isystem "$root/sdk" -I"$tls/include" \
    -Wall -Wextra -fno-exceptions -fno-rtti -Os -s -Wl,--subsystem,windows \
    app.cpp ../build/Timetable.res -L"$tls/library" -lmbedtls -lmbedx509 -lmbedcrypto \
    -lgdiplus -lgdi32 -luser32 -lshell32 -lcomctl32 -lcomdlg32 -lws2_32 -lbcrypt \
    -lole32 -luuid -lcrypt32 -lwinhttp -ladvapi32 -o ../build/Timetable-2.1.exe
cp ../web/Timetable.html ../build/Timetable-2.1.html

if command -v makensis >/dev/null; then makensis installer.nsi; fi
