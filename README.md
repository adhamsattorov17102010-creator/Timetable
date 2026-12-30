<p align="center">
  <img src="android/res/drawable-nodpi/timetable.png" width="76" alt="">
</p>

<h1 align="center">Timetable</h1>

<p align="center">Plan a school week, switch to exams, and see your next class at a glance.</p>

<p align="center">
  <strong><a href="https://github.com/adhamsattorov17102010-creator/Timetable/raw/refs/heads/main/downloads/Timetable-1.4.zip">Download Timetable 1.4</a></strong>
  &nbsp; · &nbsp; <a href="docs/sync.md">Pair your devices</a>
  &nbsp; · &nbsp; <a href="docs/build.md">Build from source</a>
</p>

![Timetable showing a sample week of classes with room numbers, the current lesson and the next class](docs/preview.png)

*The preview uses example classes. Your first timetable opens empty, with subject options, categories and themes ready to use.*

## Get started

Extract the [official ZIP](downloads/Timetable-1.4.zip) and choose the file for your device.

| Platform | File | Getting started |
| --- | --- | --- |
| Windows 10 or 11 | `Timetable-1.4.exe` | Keep the app in a permanent folder. Use the full planner or switch to the compact desktop widget. The full planner needs Microsoft Edge WebView2 Runtime. |
| Android 8 or later | `Timetable-1.4.apk` | Install the app on your phone. To update an existing official installation, install over it to keep local data. |
| Browser | `Timetable-1.4.html` | Open the file locally. You can use it offline or connect it to the Windows app on the same computer. |

The Windows executable is unsigned. Windows may show a publisher warning. The ZIP includes setup instructions and third-party notices.

<details>
<summary>Check the download on Windows</summary>

From the download folder, run this command in PowerShell.

```powershell
Get-FileHash .\Timetable-1.4.zip -Algorithm SHA256
```

Compare the result with the SHA-256 below.

```text
fc8aa80743eb533c33a5a509751efc0ce8b2329feabbda92661b6390256de702
```

</details>

## Plan your week

- Select an empty slot to add a lesson. Set its actual start and end times, room and color.
- Switch between regular lessons and exams. Alternate A and B weeks or change a single date.
- Pin the toolbar while editing. Unpin it when you want the full timetable in view.
- Open the widget for a quick look at the current or upcoming class.

## Sync Windows and Android

Use **Toolbar → Sync** in both apps. **Pair over internet** works across different networks and lets your PC catch up after it was off. **Hotspot or Wi-Fi** connects the devices directly without an internet connection.

[Pairing instructions and troubleshooting](docs/sync.md) · [Internet connection test](https://timetable-sync-26.osmo-3693.chatgpt.site/)

## Source

| Folder | Contents |
| --- | --- |
| [web](web) | Standalone HTML, CSS and JavaScript, also embedded in the Windows app |
| [windows](windows) | C++ desktop host, widget, local storage and sync |
| [android](android) | Java app, mobile planner, home screen widget and sync |
| [scripts](scripts) and [tests](tests) | Build scripts, release checks and integration tests |
| [downloads](downloads) | Official Windows, Android and browser bundle |

This repository contains the three clients. The optional encrypted sync service is deployed separately. See the [developer guide](docs/build.md) and [third-party notices](docs/Third-party-notices.txt).
