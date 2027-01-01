"""Compare the shipped public release against its source. Uses the Python standard library."""
import hashlib
import io
import json
import re
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
BUNDLE = ROOT / "downloads/Timetable-2.1.zip"
EXPECTED_SHA = "735e3ce3e6fb221e0f97d592c727332e498ef9461685e88512671c1e92bcb898"


def check(condition, message):
    if not condition:
        raise ValueError(message)


def profile(html):
    match = re.search(rb'<script id="embedded-timetable-state">window\.__EMBEDDED_TT_STATE__ = (.+?);</script>', html)
    check(match is not None, "Missing starter data in HTML")
    return json.loads(match[1])


def main():
    web = (ROOT / "web/Timetable.html").read_bytes()
    phone = (ROOT / "android/assets/planner.html").read_bytes()
    starter = (ROOT / "android/assets/starter.json").read_bytes()
    state = json.loads(starter)
    native = (ROOT / "windows/defaults.h").read_bytes()
    check(starter.strip() in native, "Windows defaults differ")
    check(profile(web) == profile(phone) == state, "Embedded starter data differs")
    check(not state["weekOverrides"] and not state["holidays"], "Unexpected calendar entries")
    for plan in (state, state["templateA"], state["templateB"]):
        check(not plan["cellData"], "Unexpected lesson entries")
        for row in plan["scheduleLayout"]:
            check(all(not cell.get("name") for cell in row["cells"]), "Unexpected lessons in layout")
    check(all(not exams["cells"] for exams in state["examState"]["sets"]), "Unexpected exams")
    check("pairedKey[65]={};" in (ROOT / "windows/pairing.h").read_text(), "Unexpected pairing state")
    manifest = ElementTree.parse(ROOT / "android/AndroidManifest.xml").getroot()
    check(manifest.get("package") == "com.timetable.school", "Wrong Android package")
    check(manifest.get("{http://schemas.android.com/apk/res/android}versionCode") == "210", "Wrong version")

    bundle_hash = hashlib.sha256(BUNDLE.read_bytes()).hexdigest()
    check(bundle_hash == EXPECTED_SHA, "Release ZIP has changed")
    with ZipFile(BUNDLE) as archive:
        members = {"Timetable-2.1." + ext for ext in ("exe", "html", "apk")} | {"Start-here.txt", "Notices.txt", "Timetable-2.1-Setup.exe"}
        check(len(archive.namelist()) == len(members) and set(archive.namelist()) == members, "Unexpected release files")
        check(archive.testzip() is None, "Damaged release")
        check(archive.read("Timetable-2.1.html") == web, "Mismatched web app")
        exe = archive.read("Timetable-2.1.exe")
        check(exe.startswith(b"MZ") and web in exe and starter.strip() in exe, "Windows assets differ")
        with ZipFile(io.BytesIO(archive.read("Timetable-2.1.apk"))) as apk:
            check(apk.testzip() is None, "Damaged Android app")
            check(apk.read("assets/starter.json") == starter, "Android starter differs")
            check(apk.read("assets/planner.html") == phone, "Android HTML differs")
        check(archive.read("Notices.txt") == (ROOT / "docs/Third-party-notices.txt").read_bytes(), "Notices differ")
    print("Timetable 2.1 passed. All three clients share an empty starter schedule.")
    print("SHA-256", bundle_hash)


if __name__ == "__main__":
    main()
