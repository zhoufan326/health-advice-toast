#include "menu_internal.hpp"

#include "identity.hpp"

#define NOMINMAX
#include <Windows.h>

#include <algorithm>

namespace {

constexpr COLORREF kBg = RGB(255, 255, 255);
constexpr COLORREF kBorder = RGB(226, 234, 228);
constexpr COLORREF kText = RGB(31, 42, 36);
constexpr COLORREF kMuted = RGB(122, 138, 128);
constexpr COLORREF kHoverBg = RGB(232, 245, 236);
constexpr COLORREF kHoverText = RGB(22, 92, 48);
constexpr COLORREF kCheck = RGB(46, 155, 79);
constexpr COLORREF kSeparator = RGB(232, 238, 234);
constexpr COLORREF kShadow = RGB(24, 48, 32);

Gdiplus::Color gp_color(COLORREF color, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color));
}

void add_round_rect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rect, float radius) {
    const float d = radius * 2.0f;
    path.AddArc(rect.X, rect.Y, d, d, 180.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

int content_height(const Metrics& m, const std::vector<PopupMenuItem>& items, int header_h) {
    int height = m.pad_y * 2 + header_h;
    for (const PopupMenuItem& item : items) {
        height += item.separator ? m.sep_h : m.item_h;
    }
    return height;
}

int item_top(const Metrics& m, const std::vector<PopupMenuItem>& items, int index, int header_h) {
    int y = m.pad_y + header_h;
    for (int i = 0; i < index; ++i) {
        y += items[static_cast<std::size_t>(i)].separator ? m.sep_h : m.item_h;
    }
    return y;
}

int measure_text_width(Gdiplus::Graphics& g, const Gdiplus::Font& font, const std::wstring& text) {
    if (text.empty()) {
        return 0;
    }
    Gdiplus::RectF bounds;
    g.MeasureString(text.c_str(), -1, &font, Gdiplus::PointF(0.0f, 0.0f), &bounds);
    return static_cast<int>(bounds.Width + 0.5f);
}

void inspect_level_flags(MenuLevel& level) {
    level.has_check_gutter = false;
    level.has_shortcut = false;
    level.has_submenu = false;
    if (level.items == nullptr) {
        return;
    }
    for (const PopupMenuItem& item : *level.items) {
        if (item.separator) {
            continue;
        }
        if (item.checkable || item.checked) {
            level.has_check_gutter = true;
        }
        if (!item.shortcut.empty()) {
            level.has_shortcut = true;
        }
        if (!item.children.empty()) {
            level.has_submenu = true;
        }
    }
}

int measure_card_width(MenuSession& session, Gdiplus::Graphics& g, const MenuLevel& level) {
    const Metrics& m = session.metrics;
    int text_w = 0;
    int shortcut_w = 0;
    if (level.items != nullptr) {
        for (const PopupMenuItem& item : *level.items) {
            if (item.separator) {
                continue;
            }
            text_w = std::max(text_w, measure_text_width(g, *session.font, item.text));
            shortcut_w = std::max(shortcut_w, measure_text_width(g, *session.shortcut_font, item.shortcut));
        }
    }

    int width = m.pad_x * 2 + m.text_pad * 2 + text_w;
    if (level.has_check_gutter) {
        width += m.check_w;
    }
    if (level.has_shortcut) {
        width += m.shortcut_gap + shortcut_w;
    }
    if (level.has_submenu) {
        width += m.chevron_w;
    }
    return std::max(width, m.min_w);
}

void draw_check(Gdiplus::Graphics& g, int x, int y, int size, const Gdiplus::Color& color) {
    Gdiplus::Pen pen(color, std::max(1.6f, size / 9.0f));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    const float left = static_cast<float>(x);
    const float top = static_cast<float>(y);
    const float s = static_cast<float>(size);
    g.DrawLine(&pen, left + s * 0.12f, top + s * 0.52f, left + s * 0.40f, top + s * 0.78f);
    g.DrawLine(&pen, left + s * 0.40f, top + s * 0.78f, left + s * 0.88f, top + s * 0.22f);
}

void draw_chevron(Gdiplus::Graphics& g, int x, int y, int size, const Gdiplus::Color& color) {
    Gdiplus::Pen pen(color, std::max(1.4f, size / 10.0f));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    const float left = static_cast<float>(x);
    const float top = static_cast<float>(y);
    const float s = static_cast<float>(size);
    g.DrawLine(&pen, left + s * 0.28f, top + s * 0.18f, left + s * 0.68f, top + s * 0.50f);
    g.DrawLine(&pen, left + s * 0.68f, top + s * 0.50f, left + s * 0.28f, top + s * 0.82f);
}

RECT work_area_from_point(POINT pt) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(monitor, &info);
    return info.rcWork;
}

}  // namespace

int scale(const Metrics& m, int value) {
    return MulDiv(value, m.dpi, 96);
}

Metrics make_metrics() {
    Metrics m;
    m.dpi = menu_system_dpi();
    m.shadow = scale(m, 14);
    m.radius = scale(m, 10);
    m.pad_x = scale(m, 6);
    m.pad_y = scale(m, 6);
    m.item_h = scale(m, 36);
    m.sep_h = scale(m, 11);
    m.text_pad = scale(m, 12);
    m.check_w = scale(m, 22);
    m.shortcut_gap = scale(m, 28);
    m.chevron_w = scale(m, 16);
    m.min_w = scale(m, 208);
    m.font_px = scale(m, 13);
    m.header_h = scale(m, 46);
    m.header_icon = scale(m, 24);
    return m;
}

int hit_test_item(const Metrics& m, const MenuLevel& level, POINT client_pt) {
    if (level.items == nullptr) {
        return -1;
    }
    const int x = client_pt.x - m.shadow;
    const int y = client_pt.y - m.shadow;
    if (x < 0 || y < 0 || x >= level.card_rect.right - level.card_rect.left ||
        y >= level.card_rect.bottom - level.card_rect.top) {
        return -1;
    }

    int cursor = m.pad_y + level.header_h;
    for (int i = 0; i < static_cast<int>(level.items->size()); ++i) {
        const PopupMenuItem& item = (*level.items)[static_cast<std::size_t>(i)];
        const int h = item.separator ? m.sep_h : m.item_h;
        if (y >= cursor && y < cursor + h) {
            return item.separator ? -1 : i;
        }
        cursor += h;
    }
    return -1;
}

void prepare_level(MenuSession& session, MenuLevel& level, const std::vector<PopupMenuItem>& items) {
    level.items = &items;
    level.hover = -1;
    inspect_level_flags(level);

    HDC screen_dc = GetDC(nullptr);
    int card_w = session.metrics.min_w;
    {
        Gdiplus::Graphics g(screen_dc);
        card_w = measure_card_width(session, g, level);
    }
    ReleaseDC(nullptr, screen_dc);

    const int card_h = content_height(session.metrics, items, level.header_h);
    level.width = card_w + session.metrics.shadow * 2;
    level.height = card_h + session.metrics.shadow * 2;

    level.header_bitmap.reset();
    if (level.header_icon != nullptr) {
        level.header_bitmap.reset(Gdiplus::Bitmap::FromHICON(level.header_icon));
    }
}

void render_level(MenuSession& session, MenuLevel& level) {
    const Metrics& m = session.metrics;
    const int window_w = level.width;
    const int window_h = level.height;

    Gdiplus::Bitmap bitmap(window_w, window_h, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&bitmap);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));

    const Gdiplus::RectF card(static_cast<float>(m.shadow),
                              static_cast<float>(m.shadow),
                              static_cast<float>(window_w - m.shadow * 2),
                              static_cast<float>(window_h - m.shadow * 2));

    for (int i = m.shadow; i >= 1; --i) {
        const float t = static_cast<float>(i) / static_cast<float>(m.shadow);
        const BYTE alpha = static_cast<BYTE>(10.0f + (1.0f - t) * 18.0f);
        Gdiplus::GraphicsPath shadow_path;
        Gdiplus::RectF shadow_rect = card;
        shadow_rect.Inflate(static_cast<float>(i) * 0.55f, static_cast<float>(i) * 0.55f);
        shadow_rect.Y += static_cast<float>(i) * 0.18f;
        add_round_rect(shadow_path, shadow_rect, static_cast<float>(m.radius) + i * 0.35f);
        Gdiplus::SolidBrush shadow_brush(gp_color(kShadow, alpha));
        g.FillPath(&shadow_brush, &shadow_path);
    }

    Gdiplus::GraphicsPath card_path;
    add_round_rect(card_path, card, static_cast<float>(m.radius));
    Gdiplus::SolidBrush bg_brush(gp_color(kBg));
    g.FillPath(&bg_brush, &card_path);
    Gdiplus::Pen border_pen(gp_color(kBorder), 1.0f);
    g.DrawPath(&border_pen, &card_path);

    if (level.items != nullptr) {
        Gdiplus::SolidBrush text_brush(gp_color(kText));
        Gdiplus::SolidBrush hover_text_brush(gp_color(kHoverText));
        Gdiplus::SolidBrush muted_brush(gp_color(kMuted));
        Gdiplus::StringFormat format;
        format.SetAlignment(Gdiplus::StringAlignmentNear);
        format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);

        Gdiplus::StringFormat shortcut_format;
        shortcut_format.SetAlignment(Gdiplus::StringAlignmentFar);
        shortcut_format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        shortcut_format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);

        if (level.header_h > 0) {
            const int header_top = m.shadow + m.pad_y;
            const int icon_size = m.header_icon;
            const int icon_x = m.shadow + m.pad_x + m.text_pad;
            const int icon_y = header_top + (level.header_h - icon_size) / 2 - scale(m, 2);
            if (level.header_bitmap != nullptr) {
                g.DrawImage(level.header_bitmap.get(), icon_x, icon_y, icon_size, icon_size);
            }

            Gdiplus::SolidBrush title_brush(gp_color(kHoverText));
            Gdiplus::StringFormat title_format;
            title_format.SetAlignment(Gdiplus::StringAlignmentNear);
            title_format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            title_format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            const int title_x = icon_x + icon_size + scale(m, 8);
            Gdiplus::RectF title_rect(static_cast<float>(title_x),
                                      static_cast<float>(header_top),
                                      static_cast<float>(window_w - m.shadow - m.pad_x - m.text_pad - title_x),
                                      static_cast<float>(level.header_h - scale(m, 4)));
            g.DrawString(app_display_name(), -1, session.font, title_rect, &title_format, &title_brush);

            const int line_y = header_top + level.header_h - scale(m, 4);
            Gdiplus::Pen sep_pen(gp_color(kSeparator), 1.0f);
            g.DrawLine(&sep_pen,
                       static_cast<float>(m.shadow + m.pad_x + m.text_pad),
                       static_cast<float>(line_y),
                       static_cast<float>(window_w - m.shadow - m.pad_x - m.text_pad),
                       static_cast<float>(line_y));
        }

        int y = m.shadow + m.pad_y + level.header_h;
        for (int i = 0; i < static_cast<int>(level.items->size()); ++i) {
            const PopupMenuItem& item = (*level.items)[static_cast<std::size_t>(i)];
            if (item.separator) {
                const int line_y = y + m.sep_h / 2;
                Gdiplus::Pen sep_pen(gp_color(kSeparator), 1.0f);
                g.DrawLine(&sep_pen,
                           static_cast<float>(m.shadow + m.pad_x + m.text_pad),
                           static_cast<float>(line_y),
                           static_cast<float>(window_w - m.shadow - m.pad_x - m.text_pad),
                           static_cast<float>(line_y));
                y += m.sep_h;
                continue;
            }

            const bool hovered = (i == level.hover);
            if (hovered) {
                Gdiplus::GraphicsPath hover_path;
                const Gdiplus::RectF hover_rect(static_cast<float>(m.shadow + m.pad_x),
                                                static_cast<float>(y + scale(m, 2)),
                                                static_cast<float>(window_w - (m.shadow + m.pad_x) * 2),
                                                static_cast<float>(m.item_h - scale(m, 4)));
                add_round_rect(hover_path, hover_rect, static_cast<float>(scale(m, 7)));
                Gdiplus::SolidBrush hover_brush(gp_color(kHoverBg));
                g.FillPath(&hover_brush, &hover_path);
            }

            int text_x = m.shadow + m.pad_x + m.text_pad;
            if (level.has_check_gutter) {
                if (item.checked) {
                    const int check_size = scale(m, 12);
                    const int check_x = text_x + scale(m, 1);
                    const int check_y = y + (m.item_h - check_size) / 2;
                    draw_check(g, check_x, check_y, check_size, gp_color(hovered ? kHoverText : kCheck));
                }
                text_x += m.check_w;
            }

            const int right_reserve = m.shadow + m.pad_x + m.text_pad + (level.has_submenu ? m.chevron_w : 0);
            Gdiplus::RectF text_rect(static_cast<float>(text_x),
                                     static_cast<float>(y),
                                     static_cast<float>(window_w - right_reserve - text_x -
                                                        (level.has_shortcut ? m.shortcut_gap : 0)),
                                     static_cast<float>(m.item_h));
            g.DrawString(item.text.c_str(),
                         -1,
                         session.font,
                         text_rect,
                         &format,
                         hovered ? &hover_text_brush : &text_brush);

            if (level.has_shortcut && !item.shortcut.empty()) {
                Gdiplus::RectF shortcut_rect(static_cast<float>(text_x),
                                             static_cast<float>(y),
                                             static_cast<float>(window_w - right_reserve - text_x),
                                             static_cast<float>(m.item_h));
                g.DrawString(item.shortcut.c_str(),
                             -1,
                             session.shortcut_font,
                             shortcut_rect,
                             &shortcut_format,
                             &muted_brush);
            }

            if (!item.children.empty()) {
                const int chevron_size = scale(m, 12);
                const int chevron_x = window_w - m.shadow - m.pad_x - m.text_pad - chevron_size + scale(m, 2);
                const int chevron_y = y + (m.item_h - chevron_size) / 2;
                draw_chevron(g, chevron_x, chevron_y, chevron_size, gp_color(hovered ? kHoverText : kMuted));
            }

            y += m.item_h;
        }
    }

    HBITMAP hbmp = nullptr;
    bitmap.GetHBITMAP(Gdiplus::Color(0, 0, 0, 0), &hbmp);
    if (hbmp == nullptr) {
        return;
    }

    HDC screen_dc = GetDC(nullptr);
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    HGDIOBJ old = SelectObject(mem_dc, hbmp);

    POINT dst{level.window_rect.left, level.window_rect.top};
    SIZE size{window_w, window_h};
    POINT src{0, 0};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(level.hwnd, screen_dc, &dst, &size, mem_dc, &src, 0, &blend, ULW_ALPHA);

    SelectObject(mem_dc, old);
    DeleteDC(mem_dc);
    ReleaseDC(nullptr, screen_dc);
    DeleteObject(hbmp);
}

void place_root_level(MenuSession& session, MenuLevel& level, POINT screen_pt) {
    const Metrics& m = session.metrics;
    const RECT work = work_area_from_point(screen_pt);
    int x = screen_pt.x - m.shadow;
    int y = screen_pt.y - level.height + m.shadow;

    if (y < work.top) {
        y = screen_pt.y - m.shadow;
    }
    if (x + level.width - m.shadow > work.right) {
        x = work.right - level.width + m.shadow;
    }
    if (x + m.shadow < work.left) {
        x = work.left - m.shadow;
    }
    if (y + level.height - m.shadow > work.bottom) {
        y = work.bottom - level.height + m.shadow;
    }
    if (y + m.shadow < work.top) {
        y = work.top - m.shadow;
    }

    level.window_rect = {x, y, x + level.width, y + level.height};
    level.card_rect = {x + m.shadow, y + m.shadow, x + level.width - m.shadow, y + level.height - m.shadow};
}

void place_submenu_level(MenuSession& session, MenuLevel& parent, MenuLevel& child, int item_index) {
    const Metrics& m = session.metrics;
    POINT anchor{parent.card_rect.right,
                 parent.card_rect.top + item_top(m, *parent.items, item_index, parent.header_h)};
    const RECT work = work_area_from_point(anchor);

    int x = parent.card_rect.right - scale(m, 6) - m.shadow;
    int y = parent.card_rect.top + item_top(m, *parent.items, item_index, parent.header_h) - m.pad_y - m.shadow;

    if (x + child.width - m.shadow > work.right) {
        x = parent.card_rect.left - child.width + m.shadow + scale(m, 6);
    }
    if (y + child.height - m.shadow > work.bottom) {
        y = work.bottom - child.height + m.shadow;
    }
    if (y + m.shadow < work.top) {
        y = work.top - m.shadow;
    }

    child.window_rect = {x, y, x + child.width, y + child.height};
    child.card_rect = {x + m.shadow, y + m.shadow, x + child.width - m.shadow, y + child.height - m.shadow};
}
