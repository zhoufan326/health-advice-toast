# health-advice-toast

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A lightweight **Windows system-tray** app that nudges you toward healthier habits using native **Windows Toast** notifications. UI language: **简体中文**（应用名：**健康建议**）。

Built with **modern C++23** and plain Win32 — few files, readable structure, suitable as a small learning project.

## Features

| Area | Behavior |
|------|----------|
| **Sit break** | After ~50 minutes of active PC use, remind you to move; resets after ~5 minutes idle |
| **Learn / hobby** | Once per day around 15:00 |
| **Sleep** | After 22:30, if still active, remind once to wind down |
| **Tip groups** | Diet, sleep, checkups, hygiene, mood, fitness, screen & sitting — each toast shows the group title |
| **Rotation** | Left-click tray or timed auto-rotation through enabled groups, **2 tips per popup** |
| **Rotation interval** | 3, 5, 10, 15, 30, 45, 60, 90, or 120 minutes; each calendar half-hour, the **first** auto rotation prefers **eye / screen** tips |
| **Tray menu** | Custom green menu: next tips, toggle groups, rotation settings, autostart, pause, quit |

Toasts use a registered **AppUserModelID** (Start Menu shortcut) so notifications show the app name and icon. Rotating tips can include OpenMoji illustrations — see [`resources/toast-images/ATTRIBUTION.txt`](resources/toast-images/ATTRIBUTION.txt).

## Screenshots

Run the app and check the notification center; tray uses a leaf icon in the overflow area on Windows 11 (`^`).

## Requirements

- Windows 10/11
- [Visual Studio](https://visualstudio.microsoft.com/) with **Desktop development with C++**
- **CMake** 3.20+ (bundled with VS or on `PATH`)
- **Windows SDK** with **C++/WinRT** headers (`cppwinrt`)

## Build

From the repository root:

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

Output:

`build/Release/AimHighKeepOn.exe`

Post-build copies `resources/toast-images/` next to the executable. Keep `AimHighKeepOn.exe` and the `toast-images` folder together.

If `AimHighKeepOn.exe` is running, stop it before linking (file lock).

## Run

1. Start `AimHighKeepOn.exe`.
2. Find **健康建议** in the tray (possibly under hidden icons).
3. **Left-click** — next rotating tips. **Right-click** — settings menu.

## Configuration

File: `%APPDATA%\AimHighKeepOn\settings.ini` (created on first run; editable while the app is closed).

```ini
sit_minutes=50
idle_reset_minutes=5
learn_hour=15
learn_minute=0
sleep_hour=22
sleep_minute=30
reminders_paused=false
tips_group_diet=true
tips_group_sleep=true
tips_group_checkup=true
tips_group_hygiene=true
tips_group_mood=true
tips_group_fitness=true
tips_group_screen=true
tips_rotation_auto=false
tips_rotation_minutes=60
```

Enable `tips_rotation_auto=true` and set `tips_rotation_minutes` to one of the supported intervals above.

## Project layout

```
src/           Application code
resources/     Icons, RC, toast images
scripts/       Helper scripts (e.g. icon generation)
CMakeLists.txt
```

## Code walkthrough (建议阅读顺序)

1. [`src/main.cpp`](src/main.cpp) — entry, `WM_TIMER`, message loop  
2. [`src/tray.cpp`](src/tray.cpp) — `Shell_NotifyIcon`, menu, toasts  
3. [`src/identity.cpp`](src/identity.cpp) — AUMID, display name, Start Menu shortcut  
4. [`src/menu.cpp`](src/menu.cpp) / [`src/menu_draw.cpp`](src/menu_draw.cpp) — custom tray menu  
5. [`src/reminder.cpp`](src/reminder.cpp) — sit / learn / sleep reminders, idle detection  
6. [`src/tips.cpp`](src/tips.cpp) — grouped tips and rotation  
7. [`src/autostart.cpp`](src/autostart.cpp) — registry Run key  
8. [`src/settings.cpp`](src/settings.cpp) — `key=value` persistence  

### Memory & pointers (teaching notes)

- Prefer value types, `std::wstring`, `std::optional`, `std::chrono`; no `new` / `delete` in app logic.
- Passing `&local` to Win32 is stack addresses for the call, not heap ownership.
- Release `HWND` / `HICON` handles in the same scope or in `WM_DESTROY`.

## Troubleshooting

| Issue | What to try |
|-------|-------------|
| No tray icon | Windows 11 overflow tray (`^`); check security software |
| No toast | Settings → Notifications → allow **健康建议** |
| Autostart broken after move | Re-enable autostart after moving the `.exe` |

## License

[MIT](LICENSE) — Copyright (c) Zhou fan（周凡）

## References

- [NotificationIcon sample](https://learn.microsoft.com/en-us/windows/win32/shell/samples-notificationicon)
- [Notification area](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)
- [中国居民膳食指南（2022）](https://dg.cnsoc.org/article/04/J4-AsD_DR3OLQMnHG0-jZA.html)
- [WHO physical activity](https://www.who.int/news-room/fact-sheets/detail/physical-activity)
- [WHO healthy diet](https://www.who.int/news-room/fact-sheets/detail/healthy-diet)