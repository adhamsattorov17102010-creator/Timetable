"""Compare the shipped public release against its source. Uses the Python standard library."""
import hashlib
import sys
import json
import re
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = {
    "Timetable-2.2.apk": "b09868bde144bd922b2a9be22db4f4495a9728b8c2b80475d771bfd696730eb6",
    "Timetable-2.2.exe": "31a523b84612f96448edf72facbcaba4f4cf4e5f5d2714d85de5c18828245dd5"
}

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
    check(manifest.get("{http://schemas.android.com/apk/res/android}versionCode") == "220", "Wrong version")

    android = "{http://schemas.android.com/apk/res/android}"
    receivers = {r.get(android+"name") for r in manifest.findall("./application/receiver")}
    check({".TimetableWidget", ".TodayWidget"} <= receivers, "Missing home screen widget")
    print("Both Android widgets registered. All starters are empty.")
    if len(sys.argv)==1:
        return
    folder=Path(sys.argv[1])
    for file, digest in EXPECTED.items():
        path=folder/file
        check(hashlib.sha256(path.read_bytes()).hexdigest()==digest,"Wrong download hash for "+file)
        if path.suffix==".exe":
            exe=path.read_bytes()
            check(exe.startswith(b"MZ") and web in exe and starter.strip() in exe,"Windows assets differ")
        else:
            with ZipFile(path) as apk:
                check(apk.testzip() is None and apk.read("assets/starter.json")==starter,"Damaged APK or wrong starter")
                page=apk.read("assets/planner.html")
                for name,ident in [(b"excel",b"twExcel"),(b"capture",b"timetable-image-export-runtime"),(b"fonts",b"ttExtraFonts")]:
                    start=page.index(b">",page.index(b'id="'+ident+b'"'))+1
                    page=page[:start]+apk.read("assets/"+name.decode()+".txt")+page[start:]
                check(page==phone,"Mobile page or offline tools differ")
    print("Both 2.2 release files match the official source and recorded hashes.")


if __name__ == "__main__":
    main()
