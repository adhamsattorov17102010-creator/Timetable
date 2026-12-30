# Connect your devices

Use the official edition on both devices. Open the Windows app and the Android app for the first connection. If they already show **Internet sync is on**, keep the existing pairing.

## Pair on different networks

1. On Windows, open **Toolbar → Sync → Pair over internet**. The eight-digit code expires after five minutes.
2. On Android, open **Toolbar → Sync → Enter PC code**. Enter that code and tap **Connect**.
3. Compare the second code on both screens. If all 12 characters match, tap **Codes match** on Android and **Allow phone** on Windows. Cancel if they differ.
4. If the schedules differ, inspect both before choosing one. On the first internet connection, **Use online copy** selects the PC timetable. Choosing a copy replaces the other schedule and shared settings.

The devices encrypt the shared schedule before uploading it. The service stores the latest encrypted copy. When the PC is off, the phone can upload changes on mobile data. The PC checks for them when Timetable starts. Enable **Start at sign-in** on Windows if you want the app to start automatically.

## Use a hotspot without internet

1. Turn on your Android phone’s hotspot and connect the PC to it. A trusted Wi-Fi network also works.
2. On Windows, open **Toolbar → Sync → Hotspot or Wi-Fi**. Leave the **Ready to pair** panel open.
3. On Android, open **Toolbar → Sync → Hotspot or Wi-Fi**. Choose **Find PC** or **Enter PC address**. For manual pairing, enter the number under **PC address for this connection** on Windows, then tap **Connect**.
4. Approve the matching codes on both devices. Keep Timetable open on Windows while syncing directly.

If Windows lists several addresses, run `ipconfig` in Command Prompt. Choose the **IPv4 Address** under **Wireless LAN adapter Wi-Fi**. Some hotspots block communication between devices. In that case, try another trusted local network.

## Link the HTML file on Windows

Open the Windows app and choose **Toolbar → Copy HTML code**. Open the local HTML file on that PC and choose **Toolbar → Connect**. Paste the code and approve the link. Keep this code private. It is separate from the eight-digit phone pairing code.

## If a change is missing

- Finish any open edit. Reopen Timetable on Android to run a fresh check if background activity was delayed.
- For internet sync, check **Last contact** and use **Sync now**. For a local pairing, check that both devices still share the hotspot.
- If two edits conflict, review the copies before selecting the whole timetable to keep. Your current view, selected week and toolbar pin stay local to each device.
- Export a backup before clearing app data or uninstalling. Sync keeps the most recent shared state and does not provide a history of old versions.

When reporting a problem, include the app version, device type, connection method and steps to reproduce it. Omit connection codes, private schedules, backups and device credentials.
