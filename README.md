<p align="center">
  <img src="android/res/drawable-nodpi/timetable.png" width="76" alt="">
</p>

<h1 align="center">Timetable</h1>

<p align="center">Plan a school week, switch to exams, and see your next class at a glance.</p>

<p align="center">
  <strong><a href="https://github.com/adhamsattorov17102010-creator/Timetable/raw/refs/heads/main/downloads/Timetable-2.1.zip">Download Timetable 2.1</a></strong>
  &nbsp; · &nbsp; <a href="docs/sync.md">Pair your devices</a>
  &nbsp; · &nbsp; <a href="docs/build.md">Build from source</a>
</p>

![Timetable showing a sample week of classes with room numbers, the current lesson and the next class](docs/preview.png)

*The preview uses example classes. Your first timetable opens empty, with subject options, categories and themes ready to use.*

## New in 2.1

- **Press feedback** starts as soon as you press a button or card with a finger, mouse or keyboard.
- **Scrolling** uses lightly damped springs at the edges. Pull the list, catch it as it returns and flick it in either direction.
- **Reduce motion** keeps the highlight without stretching or spring effects. Use your device setting or open **Toolbar → Tools → Style**, select **Reduce motion** and save.
- **Lesson mode** opens in Week on Windows and Today on Android. Your selected exam mode is preserved.

## Also included from 2.0

- **Holiday timetables** let you choose inclusive dates and add a weekly self-study schedule. The regular timetable resumes when the break ends. Dated exams remain visible.
- **Mixed weeks** show lessons and exams together. Select exam-only dates, copy a day or a week and check time conflicts before saving.
- **Widgets and alerts** include a resizable Windows widget, adjustable transparency, Android progress, optional lock-screen previews, morning summaries and separate exam reminders.
- **Sync and history** add QR pairing, a local fallback for new internet pairs, individual conflict choices and 30 days of local snapshots.
- **Tools** includes AMOLED, glass, English and Uzbek interface options, spreadsheet import and read-only week links. Anyone who has the link can read the snapshot.

Choose **Toolbar → Tools → Holidays → Choose holiday dates**. Enter the start and end, select a weekday and add each study session. Save the holiday. Leave the schedule empty for a break with no study sessions.

## Get started

Extract the [official ZIP](downloads/Timetable-2.1.zip) and choose the file for your device.

| Platform | File | Getting started |
| --- | --- | --- |
| Windows 10 or 11 | `Timetable-2.1.exe` | Run **Timetable-2.1-Setup.exe** for a Start menu shortcut, or use the portable app. Use the full planner or switch to the compact desktop widget. The full planner needs Microsoft Edge WebView2 Runtime. |
| Android 8 or later | `Timetable-2.1.apk` | Install the app on your phone. To update an existing official installation, install over it to keep local data. |
| Browser | `Timetable-2.1.html` | Open the file locally. You can use it offline or connect it to the Windows app on the same computer. |

The Windows app and installer are unsigned. Windows may show a publisher warning. The ZIP includes setup instructions and third-party notices.

<details>
<summary>Check the download on Windows</summary>

From the download folder, run this command in PowerShell.

```powershell
Get-FileHash .\Timetable-2.1.zip -Algorithm SHA256
```

Compare the result with the SHA-256 below.

```text
735e3ce3e6fb221e0f97d592c727332e498ef9461685e88512671c1e92bcb898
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
