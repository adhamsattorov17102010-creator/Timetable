#!/usr/bin/env bash
# Prepare native dependencies on Linux. Select only the target you need.
set -euo pipefail
cd "$(dirname "$0")/.."
target=${1:-windows}
case "$target" in
  windows) arch=win ;;
  test) arch=posix ;;
  *) echo "Usage: $0 [windows|test]" >&2; exit 2 ;;
esac

mkdir -p sdk/nlohmann
fetch() {
  local url="$1" dest="$2"
  if [ ! -s "$dest" ]; then
    curl --fail --location --show-error --retry 2 "$url" -o "$dest.part"
    mv "$dest.part" "$dest"
  fi
}
fetch 'https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp' sdk/nlohmann/json.hpp
echo '9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6  sdk/nlohmann/json.hpp' | sha256sum -c -
if [ "$target" = test ]; then
  fetch 'https://repo.maven.apache.org/maven2/org/json/json/20240303/json-20240303.jar' sdk/json.jar
  echo '3cf6cd6892e32e2b4c1c39e0f52f5248a2f5b37646fdfbb79a66b46b618414ed  sdk/json.jar' | sha256sum -c -
  fetch 'https://repo.maven.apache.org/maven2/org/eclipse/jdt/ecj/3.37.0/ecj-3.37.0.jar' sdk/ecj.jar
  echo 'cde026ff966b48b5e5f148b6f041ceff3cf4f85cf75155f4ec0f40e4ee14b545  sdk/ecj.jar' | sha256sum -c -
else
  fetch 'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.2903.40/microsoft.web.webview2.1.0.2903.40.nupkg' sdk/webview2.zip
  echo 'ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74  sdk/webview2.zip' | sha256sum -c -
  unzip -p sdk/webview2.zip 'build/native/include/WebView2.h' > sdk/WebView2.h
  unzip -p sdk/webview2.zip 'build/native/x86/WebView2Loader.dll' > sdk/WebView2Loader.dll
  printf '%s\n' '#include <eventtoken.h>' > sdk/EventToken.h
  echo '6f59ad578fde1f65c44b6935dab0901f014b5268e056b930fb34c0919f1bf4b9  sdk/WebView2Loader.dll' | sha256sum -c -
fi
fetch 'https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2' sdk/mbedtls-3.6.8.tar.bz2
echo 'bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b  sdk/mbedtls-3.6.8.tar.bz2' | sha256sum -c -
dest="sdk/tls-$arch"
if [ ! -f "$dest/library/Makefile" ]; then
  mkdir -p "$dest"
  tar -xjf sdk/mbedtls-3.6.8.tar.bz2 --strip-components=1 -C "$dest"
fi
if [ "$target" = windows ]; then
  make -j4 -C "$dest/library" CC="zig cc -target x86-windows-gnu" AR="zig ar" CFLAGS="-Os -ffunction-sections -fdata-sections" static
else
  make -j4 -C "$dest/library" CFLAGS="-O2 -fdata-sections -ffunction-sections" static
fi
