#!/bin/bash
# Usage: set ANDROID_HOME to an SDK containing API 35 and build-tools 35.0.0.
# Point KEYSTORE and KEY_PASSWORD_FILE at your private release key and its password file.
set -eu
cd "$(dirname "$0")"
: "${KEYSTORE:?Set KEYSTORE to your signing keystore}"
: "${KEY_PASSWORD_FILE:?Set KEY_PASSWORD_FILE to its password file}"
BT=${BUILD_TOOLS:-"$ANDROID_HOME/build-tools/35.0.0"}
API=${ANDROID_JAR:-"$ANDROID_HOME/platforms/android-35/android.jar"}
mkdir -p out/generated out/classes out/dex
"$BT/aapt2" compile --dir res -o out/res.zip
"$BT/aapt2" link -o out/base.apk -I "$API" --manifest AndroidManifest.xml -A assets --java out/generated out/res.zip
if test -n "${ECJ:-}"; then
    java -jar "$ECJ" -proc:none -1.8 -encoding UTF-8 -warn:none -cp "$API" -d out/classes $(find src out/generated -name '*.java')
else
    javac -source 8 -target 8 -encoding UTF-8 -classpath "$API" -d out/classes $(find src out/generated -name '*.java')
fi
"$BT/d8" --release --min-api 26 --lib "$API" --output out/dex $(find out/classes -name '*.class')
(cd out/dex && zip -q -0 ../base.apk classes.dex)
"$BT/zipalign" -p -f 4 out/base.apk out/aligned.apk
"$BT/apksigner" sign --ks "$KEYSTORE" --ks-pass "file:$KEY_PASSWORD_FILE" --v4-signing-enabled false --out out/Timetable.apk out/aligned.apk
"$BT/apksigner" verify -v out/Timetable.apk
"$BT/zipalign" -c 4 out/Timetable.apk
