#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/remote
tls=sdk/tls-posix
g++ -std=c++17 -Iwindows -Isdk -I"$tls/include" -O1 windows/host_test.cpp \
    -L"$tls/library" -lmbedtls -lmbedx509 -lmbedcrypto -lcrypto -lcurl -pthread -o build/host
python3 tests/prepare.py
d=build/remote/public
java -jar sdk/ecj.jar -1.8 -proc:none -encoding UTF-8 -cp sdk/json.jar -d "$d" "$d"/*.java
python3 tests/test.py
python3 tests/views.py
TIMETABLE_MANUAL=1 python3 tests/views.py
python3 tests/functionality.py
python3 tests/scroll.py
python3 tests/holidays.py

python3 tests/touch.py
