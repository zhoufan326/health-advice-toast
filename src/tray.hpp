#pragma once

#include "reminder.hpp"
#include "settings.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

struct TrayIcon {
    HWND window = nullptr;
    UINT callback_message = 0;
    HICON icon = nullptr;
    HICON balloon_icon = nullptr;
    bool added = false;
};

bool tray_add(TrayIcon& tray, HINSTANCE instance, HWND window, UINT callback_message);

void tray_remove(TrayIcon& tray);

void tray_show_balloon(TrayIcon& tray, const Reminder& reminder);

struct TrayMenuResult {
    enum class Kind {
        None,
        ToggleAutostart,
        TogglePause,
        ShowNextTips,
        ToggleTipGroup,
        ToggleTipsRotationAuto,
        SetRotationMinutes,
        Quit,
    } kind = Kind::None;

    // ToggleTipGroup: TipGroup ordinal; SetRotationMinutes: interval in minutes
    int payload = 0;
};

TrayMenuResult tray_show_context_menu(HWND window,
                                      const POINT& screen_pt,
                                      bool autostart_on,
                                      const Settings& settings);