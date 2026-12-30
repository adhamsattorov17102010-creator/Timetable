from pathlib import Path
for k in ['public']:
    pkg='com.timetable.school'
    d=Path('build/remote')/k
    d.mkdir(parents=True,exist_ok=True)
    for filename in ['Peer.java','Station.java','Internet.java','Invitation.java','Client.java']:
        src=Path('tests/Client.java') if filename=='Client.java' else Path('android/src/com/timetable/school',filename)
        data=src.read_text().replace('TT_PACKAGE',pkg).replace('a.isSiteLocalAddress()','a.isLoopbackAddress()').replace('255.255.255.255','127.0.0.1')
        (d/filename).write_text(data)
