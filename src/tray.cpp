#include "tray.hpp"

#include "identity.hpp"
#include "menu.hpp"
#include "tips.hpp"

#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <utility>
#include <vector>

namespace {

constexpr UINT kTrayCommandAutostart = 1001;
constexpr UINT kTrayCommandPause = 1002;
constexpr UINT kTrayCommandQuit = 1003;
constexpr UINT kTrayCommandNextTips = 1004;
constexpr UINT kTrayCommandTipsGroupBase = 1010;
constexpr UINT kTrayCommandTipsRotationAuto = 1020;
constexpr UINT kTrayCommandRotationBase = 1031;

constexpr std::array<int, 9> kRotationMinuteChoices = {3, 5, 10, 15, 30, 45, 60, 90, 120};

HICON load_icon_resource(HINSTANCE instance, int resource_id, int width, int height) {
    HICON icon = static_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(resource_id), IMAGE_ICON, width, height, LR_DEFAULTCOLOR));
    if (icon == nullptr) {
        icon = LoadIconW(instance, MAKEINTRESOURCEW(resource_id));
    }
    return icon;
}

PopupMenuItem make_action(UINT id, const wchar_t* text, const wchar_t* shortcut = L"") {
    PopupMenuItem item;
    item.id = id;
    item.text = text;
    item.shortcut = shortcut;
    return item;
}

PopupMenuItem make_check(UINT id, const wchar_t* text, bool checked, const wchar_t* shortcut = L"") {
    PopupMenuItem item;
    item.id = id;
    item.text = text;
    item.shortcut = shortcut;
    item.checked = checked;
    item.checkable = true;
    return item;
}

PopupMenuItem make_separator() {
    PopupMenuItem item;
    item.separator = true;
    return item;
}

PopupMenuItem make_submenu(const wchar_t* text, const wchar_t* shortcut, std::vector<PopupMenuItem> children) {
    PopupMenuItem item;
    item.text = text;
    item.shortcut = shortcut;
    item.children = std::move(children);
    return item;
}

TrayMenuResult map_tray_command(UINT cmd) {
    if (cmd == kTrayCommandAutostart) {
        return {.kind = TrayMenuResult::Kind::ToggleAutostart};
    }
    if (cmd == kTrayCommandPause) {
        return {.kind = TrayMenuResult::Kind::TogglePause};
    }
    if (cmd == kTrayCommandNextTips) {
        return {.kind = TrayMenuResult::Kind::ShowNextTips};
    }
    if (cmd == kTrayCommandTipsRotationAuto) {
        return {.kind = TrayMenuResult::Kind::ToggleTipsRotationAuto};
    }
    if (cmd == kTrayCommandQuit) {
        return {.kind = TrayMenuResult::Kind::Quit};
    }
    if (cmd >= kTrayCommandTipsGroupBase &&
        cmd < kTrayCommandTipsGroupBase + static_cast<UINT>(kTipGroupCount)) {
        return {.kind = TrayMenuResult::Kind::ToggleTipGroup,
                .payload = static_cast<int>(cmd - kTrayCommandTipsGroupBase)};
    }
    if (cmd >= kTrayCommandRotationBase &&
        cmd < kTrayCommandRotationBase + kRotationMinuteChoices.size()) {
        const std::size_t index = cmd - kTrayCommandRotationBase;
        return {.kind = TrayMenuResult::Kind::SetRotationMinutes,
                .payload = kRotationMinuteChoices[index]};
    }
    return {};
}

std::wstring xml_escape(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size());
    for (const wchar_t ch : text) {
        switch (ch) {
            case L'&':
                out += L"&amp;";
                break;
            case L'<':
                out += L"&lt;";
                break;
            case L'>':
                out += L"&gt;";
                break;
            case L'"':
                out += L"&quot;";
                break;
            case L'\'':
                out += L"&apos;";
                break;
            default:
                out += ch;
                break;
        }
    }
    return out;
}

std::wstring file_uri(const std::filesystem::path& path) {
    std::wstring uri = L"file:///" + path.wstring();
    for (wchar_t& ch : uri) {
        if (ch == L'\\') {
            ch = L'/';
        }
    }
    return xml_escape(uri);
}

bool show_toast(const Reminder& reminder) {
    try {
        std::wstring xml = L"<toast><visual><binding template=\"ToastGeneric\">";
        xml += L"<text>" + xml_escape(reminder.title) + L"</text>";
        xml += L"<text>" + xml_escape(reminder.body) + L"</text>";
        if (!reminder.toast_image.empty()) {
            const auto image_path = exe_path().parent_path() / L"toast-images" / reminder.toast_image;
            std::error_code ec;
            if (std::filesystem::exists(image_path, ec)) {
                xml += L"<image src=\"" + file_uri(image_path) + L"\"/>";
            }
        }
        xml += L"</binding></visual></toast>";

        winrt::Windows::Data::Xml::Dom::XmlDocument doc;
        doc.LoadXml(xml);

        winrt::Windows::UI::Notifications::ToastNotification toast{doc};
        const auto notifier =
            winrt::Windows::UI::Notifications::ToastNotificationManager::CreateToastNotifier(app_user_model_id());
        notifier.Show(toast);
        return true;
    } catch (const winrt::hresult_error&) {
        return false;
    }
}

}  // namespace

bool tray_add(TrayIcon& tray, HINSTANCE instance, HWND window, UINT callback_message) {
    tray.window = window;
    tray.callback_message = callback_message;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = window;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    nid.uCallbackMessage = callback_message;

    const int tray_w = GetSystemMetrics(SM_CXSMICON);
    const int tray_h = GetSystemMetrics(SM_CYSMICON);
    nid.hIcon = load_icon_resource(instance, 1, tray_w, tray_h);
    if (nid.hIcon == nullptr) {
        nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    tray.icon = nid.hIcon;
    const int notify_icon = menu_scale_for_system(64);
    tray.balloon_icon = load_icon_resource(instance, 2, notify_icon, notify_icon);
    if (tray.balloon_icon == nullptr) {
        tray.balloon_icon = load_icon_resource(instance, 2, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    }

    StringCchCopyW(nid.szTip, ARRAYSIZE(nid.szTip), app_display_name());

    if (!Shell_NotifyIconW(NIM_ADD, &nid)) {
        return false;
    }

    nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &nid);

    tray.added = true;
    return true;
}

void tray_remove(TrayIcon& tray) {
    if (!tray.added) {
        return;
    }

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = tray.window;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (tray.icon != nullptr) {
        DestroyIcon(tray.icon);
        tray.icon = nullptr;
    }
    if (tray.balloon_icon != nullptr) {
        DestroyIcon(tray.balloon_icon);
        tray.balloon_icon = nullptr;
    }
    tray.added = false;
}

void tray_show_balloon(TrayIcon& tray, const Reminder& reminder) {
    if (show_toast(reminder)) {
        return;
    }

    if (!tray.added) {
        return;
    }

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = tray.window;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    if (tray.balloon_icon != nullptr) {
        nid.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
        nid.hBalloonIcon = tray.balloon_icon;
    } else {
        nid.dwInfoFlags = NIIF_INFO;
    }

    StringCchCopyW(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), reminder.title.c_str());
    StringCchCopyW(nid.szInfo, ARRAYSIZE(nid.szInfo), reminder.body.c_str());

    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

TrayMenuResult tray_show_context_menu(HWND window,
                                      const POINT& screen_pt,
                                      bool autostart_on,
                                      const Settings& settings) {
    std::vector<PopupMenuItem> group_items;
    group_items.reserve(static_cast<std::size_t>(kTipGroupCount));
    for (int i = 0; i < kTipGroupCount; ++i) {
        const auto group = static_cast<TipGroup>(i);
        group_items.push_back(make_check(kTrayCommandTipsGroupBase + static_cast<UINT>(i),
                                         tip_group_title(group),
                                         tip_group_enabled(settings, group)));
    }

    std::vector<PopupMenuItem> rotation_items;
    rotation_items.push_back(make_check(kTrayCommandTipsRotationAuto, L"自动轮动提醒", settings.tips_rotation_auto));
    rotation_items.push_back(make_separator());
    for (std::size_t i = 0; i < kRotationMinuteChoices.size(); ++i) {
        const int minutes = kRotationMinuteChoices[i];
        wchar_t label[32];
        swprintf_s(label, L"每 %d 分钟", minutes);
        rotation_items.push_back(
            make_check(kTrayCommandRotationBase + static_cast<UINT>(i), label, settings.tips_rotation_minutes == minutes));
    }

    std::vector<PopupMenuItem> items;
    items.push_back(make_action(kTrayCommandNextTips, L"立即换下一条建议", L"N"));
    items.push_back(make_check(kTrayCommandAutostart, L"开机自启动", autostart_on, L"A"));
    items.push_back(make_check(kTrayCommandPause, L"暂停提醒", settings.reminders_paused, L"P"));
    items.push_back(make_separator());
    items.push_back(make_submenu(L"建议分组", L"G", std::move(group_items)));
    items.push_back(make_submenu(L"轮动提醒", L"R", std::move(rotation_items)));
    items.push_back(make_separator());
    items.push_back(make_action(kTrayCommandQuit, L"退出", L"Q"));

    const int header_icon_size = menu_scale_for_system(24);
    HICON header_icon = load_icon_resource(GetModuleHandleW(nullptr), 1, header_icon_size, header_icon_size);

    SetForegroundWindow(window);
    const UINT cmd = show_popup_menu(window, screen_pt, items, header_icon);
    if (header_icon != nullptr) {
        DestroyIcon(header_icon);
    }

    return map_tray_command(cmd);
}
