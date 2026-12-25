#include "menu.hpp"
#include "menu_internal.hpp"

#define NOMINMAX
#include <Windows.h>
#include <windowsx.h>

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>

namespace {

constexpr wchar_t kMenuClass[] = L"AimHighKeepOn.PopupMenu";

void destroy_level(MenuLevel& level) {
    if (level.hwnd != nullptr) {
        DestroyWindow(level.hwnd);
        level.hwnd = nullptr;
    }
    level.items = nullptr;
    level.hover = -1;
    level.header_bitmap.reset();
}

void close_from_level(MenuSession& session, int level_index) {
    for (int i = session.level_count - 1; i >= level_index; --i) {
        destroy_level(session.levels[i]);
    }
    session.level_count = std::min(session.level_count, level_index);
}

LRESULT CALLBACK MenuWndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

bool ensure_menu_class(HINSTANCE instance) {
    WNDCLASSW wc{};
    if (GetClassInfoW(instance, kMenuClass, &wc)) {
        return true;
    }
    wc.lpfnWndProc = MenuWndProc;
    wc.hInstance = instance;
    wc.lpszClassName = kMenuClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    return RegisterClassW(&wc) != 0;
}

bool create_level_window(MenuSession& session, MenuLevel& level) {
    level.hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                 kMenuClass,
                                 L"",
                                 WS_POPUP,
                                 level.window_rect.left,
                                 level.window_rect.top,
                                 level.width,
                                 level.height,
                                 nullptr,
                                 nullptr,
                                 session.instance,
                                 &session);
    if (level.hwnd == nullptr) {
        return false;
    }
    ShowWindow(level.hwnd, SW_SHOW);
    render_level(session, level);
    return true;
}

void open_submenu(MenuSession& session, int item_index) {
    if (session.level_count < 1 || session.levels[0].items == nullptr) {
        return;
    }
    const PopupMenuItem& item = (*session.levels[0].items)[static_cast<std::size_t>(item_index)];
    if (item.children.empty()) {
        close_from_level(session, 1);
        return;
    }
    if (session.level_count == 2 && session.levels[1].items == &item.children) {
        return;
    }

    close_from_level(session, 1);
    MenuLevel& child = session.levels[1];
    child.header_h = 0;
    child.header_icon = nullptr;
    prepare_level(session, child, item.children);
    place_submenu_level(session, session.levels[0], child, item_index);
    if (!create_level_window(session, child)) {
        return;
    }
    session.level_count = 2;
}

int level_index_from_point(const MenuSession& session, POINT screen_pt) {
    for (int i = session.level_count - 1; i >= 0; --i) {
        const RECT& card = session.levels[i].card_rect;
        if (PtInRect(&card, screen_pt)) {
            return i;
        }
    }
    return -1;
}

void finish_session(MenuSession& session, UINT result) {
    session.result = result;
    session.done = true;
}

void activate_item(MenuSession& session, int level_index, int item_index) {
    if (level_index < 0 || item_index < 0) {
        return;
    }
    MenuLevel& level = session.levels[level_index];
    if (level.items == nullptr || item_index >= static_cast<int>(level.items->size())) {
        return;
    }
    const PopupMenuItem& item = (*level.items)[static_cast<std::size_t>(item_index)];
    if (item.separator) {
        return;
    }
    if (!item.children.empty()) {
        open_submenu(session, item_index);
        return;
    }
    finish_session(session, item.id);
}

void update_hover(MenuSession& session, POINT screen_pt) {
    const int level_index = level_index_from_point(session, screen_pt);
    if (level_index < 0) {
        return;
    }

    MenuLevel& level = session.levels[level_index];
    POINT client = screen_pt;
    client.x -= level.window_rect.left;
    client.y -= level.window_rect.top;
    const int hover = hit_test_item(session.metrics, level, client);
    if (hover == level.hover) {
        if (level_index == 0 && hover >= 0) {
            open_submenu(session, hover);
        }
        return;
    }

    level.hover = hover;
    render_level(session, level);

    if (level_index == 0) {
        if (hover >= 0) {
            open_submenu(session, hover);
        } else {
            close_from_level(session, 1);
        }
    }
}

int next_actionable_index(const std::vector<PopupMenuItem>& items, int start, int step) {
    if (items.empty()) {
        return -1;
    }
    const int count = static_cast<int>(items.size());
    int index = start;
    for (int i = 0; i < count; ++i) {
        index = (index + step + count) % count;
        if (!items[static_cast<std::size_t>(index)].separator) {
            return index;
        }
    }
    return -1;
}

void move_hover(MenuSession& session, int step) {
    const int level_index = session.level_count - 1;
    if (level_index < 0) {
        return;
    }
    MenuLevel& level = session.levels[level_index];
    if (level.items == nullptr) {
        return;
    }
    const int start = level.hover < 0 ? (step > 0 ? -1 : 0) : level.hover;
    const int next = next_actionable_index(*level.items, start, step);
    if (next < 0) {
        return;
    }
    level.hover = next;
    render_level(session, level);
    if (level_index == 0) {
        const PopupMenuItem& item = (*level.items)[static_cast<std::size_t>(next)];
        if (!item.children.empty()) {
            open_submenu(session, next);
        } else {
            close_from_level(session, 1);
        }
    }
}

bool handle_shortcut(MenuSession& session, wchar_t ch) {
    if (ch >= L'a' && ch <= L'z') {
        ch = static_cast<wchar_t>(ch - L'a' + L'A');
    }
    for (int level_index = session.level_count - 1; level_index >= 0; --level_index) {
        const MenuLevel& level = session.levels[level_index];
        if (level.items == nullptr) {
            continue;
        }
        for (int i = 0; i < static_cast<int>(level.items->size()); ++i) {
            const PopupMenuItem& item = (*level.items)[static_cast<std::size_t>(i)];
            if (item.shortcut.size() == 1 && item.shortcut[0] == ch) {
                activate_item(session, level_index, i);
                return true;
            }
        }
    }
    return false;
}

void handle_keydown(MenuSession& session, WPARAM key) {
    switch (key) {
        case VK_ESCAPE:
            if (session.level_count > 1) {
                close_from_level(session, 1);
                session.levels[0].hover = -1;
                render_level(session, session.levels[0]);
            } else {
                finish_session(session, 0);
            }
            break;
        case VK_UP:
            move_hover(session, -1);
            break;
        case VK_DOWN:
            move_hover(session, 1);
            break;
        case VK_RIGHT: {
            MenuLevel& root = session.levels[0];
            if (session.level_count == 1 && root.hover >= 0) {
                open_submenu(session, root.hover);
                if (session.level_count == 2) {
                    session.levels[1].hover = next_actionable_index(*session.levels[1].items, -1, 1);
                    render_level(session, session.levels[1]);
                }
            }
            break;
        }
        case VK_LEFT:
            if (session.level_count > 1) {
                close_from_level(session, 1);
            }
            break;
        case VK_RETURN:
        case VK_SPACE: {
            const int level_index = session.level_count - 1;
            if (level_index >= 0) {
                activate_item(session, level_index, session.levels[level_index].hover);
            }
            break;
        }
        default:
            break;
    }
}

void handle_pointer(MenuSession& session, UINT message, POINT screen_pt) {
    if (message == WM_MOUSEMOVE) {
        update_hover(session, screen_pt);
        return;
    }
    if (message == WM_LBUTTONUP || message == WM_RBUTTONUP) {
        const int level_index = level_index_from_point(session, screen_pt);
        if (level_index < 0) {
            finish_session(session, 0);
            return;
        }
        MenuLevel& level = session.levels[level_index];
        POINT client = screen_pt;
        client.x -= level.window_rect.left;
        client.y -= level.window_rect.top;
        activate_item(session, level_index, hit_test_item(session.metrics, level, client));
        return;
    }
    if (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN) {
        if (level_index_from_point(session, screen_pt) < 0) {
            finish_session(session, 0);
        }
    }
}

LRESULT CALLBACK MenuWndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    auto* session = reinterpret_cast<MenuSession*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (session == nullptr) {
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    switch (message) {
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            ClientToScreen(hwnd, &pt);
            handle_pointer(*session, message, pt);
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            handle_keydown(*session, wparam);
            return 0;
        case WM_CHAR:
            handle_shortcut(*session, static_cast<wchar_t>(wparam));
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

}  // namespace

int menu_system_dpi() {
    const int dpi = static_cast<int>(GetDpiForSystem());
    return dpi > 0 ? dpi : 96;
}

int menu_scale_for_system(int logical_px_at_96dpi) {
    return MulDiv(logical_px_at_96dpi, menu_system_dpi(), 96);
}

UINT show_popup_menu(HWND owner,
                     POINT screen_pt,
                     const std::vector<PopupMenuItem>& items,
                     HICON header_icon) {
    if (items.empty()) {
        return 0;
    }

    MenuSession session;
    session.instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(owner, GWLP_HINSTANCE));
    if (session.instance == nullptr) {
        session.instance = GetModuleHandleW(nullptr);
    }
    session.metrics = make_metrics();

    Gdiplus::FontFamily yahei(L"Microsoft YaHei UI");
    Gdiplus::FontFamily fallback(L"Segoe UI");
    const Gdiplus::FontFamily* family = yahei.IsAvailable() ? &yahei : &fallback;
    Gdiplus::Font font(family, static_cast<Gdiplus::REAL>(session.metrics.font_px), Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    Gdiplus::Font shortcut_font(
        family, static_cast<Gdiplus::REAL>(session.metrics.font_px - scale(session.metrics, 1)),
        Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    session.font = &font;
    session.shortcut_font = &shortcut_font;

    if (!ensure_menu_class(session.instance)) {
        PostMessageW(owner, WM_NULL, 0, 0);
        return 0;
    }

    session.levels[0].header_icon = header_icon;
    session.levels[0].header_h = header_icon != nullptr ? session.metrics.header_h : 0;
    prepare_level(session, session.levels[0], items);
    place_root_level(session, session.levels[0], screen_pt);
    if (create_level_window(session, session.levels[0])) {
        session.level_count = 1;

        SetForegroundWindow(session.levels[0].hwnd);
        SetFocus(session.levels[0].hwnd);
        SetCapture(session.levels[0].hwnd);

        MSG msg{};
        while (!session.done) {
            const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
            if (got == 0) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                break;
            }
            if (got < 0) {
                break;
            }

            // 捕获期间，菜单外的鼠标消息仍进捕获窗口；坐标用屏幕点更稳。
            if (msg.message == WM_MOUSEMOVE || msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP ||
                msg.message == WM_RBUTTONDOWN || msg.message == WM_RBUTTONUP || msg.message == WM_MBUTTONDOWN) {
                handle_pointer(session, msg.message, msg.pt);
                continue;
            }

            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        ReleaseCapture();
        close_from_level(session, 0);
    }

    // 托盘菜单惯例：补一条空消息，避免关闭后托盘图标状态卡住
    PostMessageW(owner, WM_NULL, 0, 0);
    return session.result;
}
