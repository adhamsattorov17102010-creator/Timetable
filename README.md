<p align="center">
  <img src="android/res/drawable-nodpi/timetable.png" width="76" alt="">
</p>

<h1 align="center">Timetable</h1>

<p align="center">Plan a school week, switch to exams, and see your next class at a glance.</p>

<p align="center">
  <strong><a href="https://github.com/adhamsattorov17102010-creator/Timetable/releases/download/v2.2/Timetable-2.2.exe">Download for Windows</a></strong>
  &nbsp; · &nbsp; <strong><a href="https://github.com/adhamsattorov17102010-creator/Timetable/releases/download/v2.2/Timetable-2.2.apk">Download for Android</a></strong>
  &nbsp; · &nbsp; <a href="docs/sync.md">Pair your devices</a>
  &nbsp; · &nbsp; <a href="docs/build.md">Build from source</a>
</p>

![Timetable showing a sample week of classes with room numbers, the current lesson and the next class](docs/preview.png)

*The preview uses example classes. Your first timetable opens empty, with subject options, categories and themes ready to use.*

## New in 2.2

- **Today widget for Android** lists the full day in order, including past classes, live sessions, exams and self-study. Long days scroll. Touch and hold an empty area of the home screen, choose **Widgets → Timetable** and drag **Timetable · Today** into place. Resize it to see more rows. Tap the date or a row to open Today. The compact widget remains available.
- **Faster startup** opens Today directly on Android. Windows starts its full view before initializing phone sync. Both clients load spreadsheet import, screenshot export and alternate fonts only when needed. Those tools remain available offline.
- **Sharper icons** use an adaptive Android vector, an SVG within the app and a Windows icon with separate sizes for different displays.
- **Holidays** pause weekly lessons and date-specific lesson edits from the first through the last selected day. Self-study sessions and dated exams stay visible. Removing a holiday restores the regular schedule.

## Included from 2.1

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

| Platform | Download | Getting started |
| --- | --- | --- |
| Windows 10 or 11 | [Timetable-2.2.exe](https://github.com/adhamsattorov17102010-creator/Timetable/releases/download/v2.2/Timetable-2.2.exe) | Close the previous version and open the portable app. The full planner needs Microsoft Edge WebView2 Runtime. Windows may show a publisher warning because the file is unsigned. |
| Android 8 or later | [Timetable-2.2.apk](https://github.com/adhamsattorov17102010-creator/Timetable/releases/download/v2.2/Timetable-2.2.apk) | Install over your existing official app to retain local data. |
| Browser | [Timetable.html](https://github.com/adhamsattorov17102010-creator/Timetable/raw/refs/heads/main/web/Timetable.html) | Save and open the file locally. Browser storage can depend on the file path. Back up your schedule before changing paths. |

<details>
<summary>Verify the Windows and Android downloads</summary>

Run `Get-FileHash .\Timetable-2.2.* -Algorithm SHA256` in PowerShell and compare the matching file.

```text
31a523b84612f96448edf72facbcaba4f4cf4e5f5d2714d85de5c18828245dd5  Timetable-2.2.exe
b09868bde144bd922b2a9be22db4f4495a9728b8c2b80475d771bfd696730eb6  Timetable-2.2.apk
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
| [downloads](downloads) | Earlier releases archived for existing links |

This repository contains the three clients. The optional encrypted sync service is deployed separately. See the [developer guide](docs/build.md) and [third-party notices](docs/Third-party-notices.txt).
