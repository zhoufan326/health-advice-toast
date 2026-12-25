#include "autostart.hpp"
#include "identity.hpp"
#include "reminder.hpp"
#include "settings.hpp"
#include "tips.hpp"
#include "tray.hpp"

#define NOMINMAX
#include <Windows.h>
#include <objbase.h>
#include <objidl.h>
#include <gdiplus.h>

#include <chrono>

namespace {

constexpr wchar_t kWindowClass[] = L"AimHighKeepOn.MessageWindow";
constexpr UINT kTimerId = 1;
constexpr UINT kTimerIntervalMs = 30'000;
constexpr UINT kTrayCallbackMessage = WM_APP + 1;

struct AppState {
    Settings settings;
    ReminderState reminder_state;
    TrayIcon tray;
    std::chrono::steady_clock::time_point last_tip_rotation{std::chrono::steady_clock::now()};
    int screen_priority_half_key = -1;
};

AppState* app_from_hwnd(HWND hwnd) {
    return reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

void show_reminder_if_any(TrayIcon& tray, const std::optional<Reminder>& reminder) {
    if (reminder.has_value()) {
        tray_show_balloon(tray, *reminder);
    }
}

void show_rotating_tips(AppState& app) {
    if (auto tips = take_next_rotating_tips(app.settings)) {
        tray_show_balloon(app.tray, *tips);
        app.last_tip_rotation = std::chrono::steady_clock::now();
    }
}

void tick_reminders(AppState& app) {
    const auto tick_now = std::chrono::steady_clock::now();

    if (!app.settings.reminders_paused) {
        const LocalTime now = local_time_now();
        reset_if_new_day(app.reminder_state, now);

        const auto idle_threshold = std::chrono::minutes{app.settings.idle_reset_minutes};
        const bool user_idle = is_user_idle(idle_threshold);

        update_activity_session(app.reminder_state, user_idle);

        if (auto sit = check_sit_break(app.settings, app.reminder_state, user_idle)) {
            tray_show_balloon(app.tray, *sit);
            mark_sit_reminded(app.reminder_state);
        }

        show_reminder_if_any(app.tray, check_learn_hobby(app.settings, now, app.reminder_state));
        show_reminder_if_any(app.tray, check_sleep(app.settings, now, app.reminder_state, user_idle));

        if (auto rotating =
                check_rotating_tips(app.settings, app.last_tip_rotation, tick_now, app.screen_priority_half_key)) {
            tray_show_balloon(app.tray, *rotating);
            app.last_tip_rotation = tick_now;
        }
    }
}

template <typename Fn>
void update_settings(AppState& app, Fn&& fn) {
    fn(app.settings);
    save_settings(app.settings);
}

void toggle_tip_group(AppState& app, TipGroup group) {
    const bool next = !tip_group_enabled(app.settings, group);
    set_tip_group_enabled(app.settings, group, next);
    save_settings(app.settings);
}

void handle_tray_menu(AppState& app, HWND hwnd) {
    const bool autostart_on = autostart_is_enabled();
    POINT pt{};
    GetCursorPos(&pt);

    const TrayMenuResult result = tray_show_context_menu(hwnd, pt, autostart_on, app.settings);
    switch (result.kind) {
        case TrayMenuResult::Kind::ToggleAutostart:
            autostart_set_enabled(!autostart_on);
            break;
        case TrayMenuResult::Kind::TogglePause:
            update_settings(app, [](Settings& s) { s.reminders_paused = !s.reminders_paused; });
            break;
        case TrayMenuResult::Kind::ShowNextTips:
            show_rotating_tips(app);
            break;
        case TrayMenuResult::Kind::ToggleTipGroup:
            if (result.payload >= 0 && result.payload < kTipGroupCount) {
                toggle_tip_group(app, static_cast<TipGroup>(result.payload));
            }
            break;
        case TrayMenuResult::Kind::ToggleTipsRotationAuto:
            update_settings(app, [](Settings& s) { s.tips_rotation_auto = !s.tips_rotation_auto; });
            break;
        case TrayMenuResult::Kind::SetRotationMinutes:
            update_settings(app, [&](Settings& s) { s.tips_rotation_minutes = result.payload; });
            break;
        case TrayMenuResult::Kind::Quit:
            DestroyWindow(hwnd);
            break;
        case TrayMenuResult::Kind::None:
            break;
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    AppState* app = app_from_hwnd(hwnd);

    switch (message) {
        case WM_CREATE: {
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
            app = reinterpret_cast<AppState*>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));

            app->settings = load_settings();
            app->last_tip_rotation = std::chrono::steady_clock::now();

            if (!tray_add(app->tray, create->hInstance, hwnd, kTrayCallbackMessage)) {
                MessageBoxW(hwnd, L"无法创建托盘图标，请查看 README 中的排错说明。", app_display_name(), MB_ICONERROR);
                return -1;
            }

            SetTimer(hwnd, kTimerId, kTimerIntervalMs, nullptr);
            tick_reminders(*app);
            return 0;
        }

        case WM_TIMER:
            if (wparam == kTimerId && app != nullptr) {
                tick_reminders(*app);
            }
            return 0;

        case kTrayCallbackMessage:
            if (app != nullptr) {
                switch (LOWORD(lparam)) {
                    case WM_LBUTTONUP:
                        show_rotating_tips(*app);
                        break;
                    case WM_CONTEXTMENU:
                        handle_tray_menu(*app, hwnd);
                        break;
                    default:
                        break;
                }
            }
            return 0;

        case WM_DESTROY:
            if (app != nullptr) {
                KillTimer(hwnd, kTimerId);
                tray_remove(app->tray);
            }
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Gdiplus::GdiplusStartupInput gdiplus_input;
    ULONG_PTR gdiplus_token = 0;
    if (Gdiplus::GdiplusStartup(&gdiplus_token, &gdiplus_input, nullptr) != Gdiplus::Ok) {
        CoUninitialize();
        return 1;
    }

    register_notification_identity();

    AppState app{};

    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kWindowClass;
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0,
                                kWindowClass,
                                app_display_name(),
                                0,
                                0,
                                0,
                                0,
                                0,
                                HWND_MESSAGE,
                                nullptr,
                                instance,
                                &app);
    if (!hwnd) {
        Gdiplus::GdiplusShutdown(gdiplus_token);
        CoUninitialize();
        return 1;
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Gdiplus::GdiplusShutdown(gdiplus_token);
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
