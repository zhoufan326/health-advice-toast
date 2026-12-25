#pragma once

#define NOMINMAX
#include <Windows.h>

#include <string>
#include <vector>

// 自定义托盘弹出菜单的一项。separator 为 true 时忽略其余字段。
struct PopupMenuItem {
    UINT id = 0;
    std::wstring text;
    std::wstring shortcut;
    bool separator = false;
    bool checked = false;
    bool checkable = false;
    std::vector<PopupMenuItem> children;
};

// 在屏幕坐标处弹出简约菜单，返回选中项 id；取消则返回 0。
// header_icon 画在主菜单顶部，可为空。
UINT show_popup_menu(HWND owner,
                     POINT screen_pt,
                     const std::vector<PopupMenuItem>& items,
                     HICON header_icon);

int menu_system_dpi();
int menu_scale_for_system(int logical_px_at_96dpi);
