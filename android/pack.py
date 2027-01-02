"""Build the Android startup document without loading export tools at launch."""
from pathlib import Path
import shutil
src=Path("assets")
out=Path("out/packed")
out.mkdir(parents=True,exist_ok=True)
shutil.copyfile(src/"starter.json",out/"starter.json")
html=(src/"planner.html").read_text(encoding="utf-8")
for key,ident,closing in [
    ("excel","twExcel","</script>"),
    ("capture","timetable-image-export-runtime","</script>"),
    ("fonts","ttExtraFonts","</style>"),
]:
    start=html.index(">",html.index('id="'+ident+'"'))+1
    end=html.index(closing,start)
    assert end>start
    (out/(key+".txt")).write_text(html[start:end],encoding="utf-8")
    html=html[:start]+html[end:]
(out/"planner.html").write_text(html,encoding="utf-8")
