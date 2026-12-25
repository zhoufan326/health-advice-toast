#pragma once

#include "menu.hpp"

#include <gdiplus.h>
#include <memory>

struct Metrics {
    int dpi = 96;
    int shadow = 14;
    int radius = 10;
    int pad_x = 6;
    int pad_y = 6;
    int item_h = 36;
    int sep_h = 11;
    int text_pad = 12;
    int check_w = 22;
    int shortcut_gap = 28;
    int chevron_w = 16;
    int min_w = 208;
    int font_px = 13;
    int header_h = 46;
    int header_icon = 24;
};

struct MenuLevel {
    HWND hwnd = nullptr;
    const std::vector<PopupMenuItem>* items = nullptr;
    RECT window_rect{};
    RECT card_rect{};
    int hover = -1;
    int width = 0;
    int height = 0;
    bool has_check_gutter = false;
    bool has_shortcut = false;
    bool has_submenu = false;
    int header_h = 0;
    HICON header_icon = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> header_bitmap;
};

struct MenuSession {
    HINSTANCE instance = nullptr;
    Metrics metrics{};
    Gdiplus::Font* font = nullptr;
    Gdiplus::Font* shortcut_font = nullptr;
    MenuLevel levels[2]{};
    int level_count = 0;
    UINT result = 0;
    bool done = false;
};

int scale(const Metrics& m, int value);
Metrics make_metrics();
void prepare_level(MenuSession& session, MenuLevel& level, const std::vector<PopupMenuItem>& items);
void render_level(MenuSession& session, MenuLevel& level);
void place_root_level(MenuSession& session, MenuLevel& level, POINT screen_pt);
void place_submenu_level(MenuSession& session, MenuLevel& parent, MenuLevel& child, int item_index);
int hit_test_item(const Metrics& m, const MenuLevel& level, POINT client_pt);
