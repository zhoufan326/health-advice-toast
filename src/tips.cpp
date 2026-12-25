#include "tips.hpp"

#include <array>
#include <chrono>
#include <string>

namespace {

constexpr int kTipsPerPopup = 2;

int wrap_index(int index, int count) {
    if (count <= 0) {
        return 0;
    }
    int wrapped = index % count;
    if (wrapped < 0) {
        wrapped += count;
    }
    return wrapped;
}

#include "tips_data.inc"

struct TipGroupMeta {
    bool Settings::* enabled;
    int Settings::* next_index;
    const wchar_t* title;
    const wchar_t* toast_image;
    const wchar_t* const* lines;
    int line_count;
};

constexpr std::array<TipGroupMeta, kTipGroupCount> kTipGroupMeta{{
    {&Settings::tips_group_diet, &Settings::tips_next_index_diet, L"饮食建议", L"diet.png", kDietTips.data(),
     static_cast<int>(kDietTips.size())},
    {&Settings::tips_group_sleep, &Settings::tips_next_index_sleep, L"睡眠", L"sleep.png", kSleepTips.data(),
     static_cast<int>(kSleepTips.size())},
    {&Settings::tips_group_checkup, &Settings::tips_next_index_checkup, L"体检预防", L"checkup.png",
     kCheckupTips.data(), static_cast<int>(kCheckupTips.size())},
    {&Settings::tips_group_hygiene, &Settings::tips_next_index_hygiene, L"卫生习惯", L"hygiene.png",
     kHygieneTips.data(), static_cast<int>(kHygieneTips.size())},
    {&Settings::tips_group_mood, &Settings::tips_next_index_mood, L"情绪心理", L"mood.png", kMoodTips.data(),
     static_cast<int>(kMoodTips.size())},
    {&Settings::tips_group_fitness, &Settings::tips_next_index_fitness, L"健身减脂", L"fitness.png",
     kFitnessTips.data(), static_cast<int>(kFitnessTips.size())},
    {&Settings::tips_group_screen, &Settings::tips_next_index_screen, L"用眼与久坐", L"screen.png",
     kScreenTips.data(), static_cast<int>(kScreenTips.size())},
}};

const TipGroupMeta* meta_for(TipGroup group) {
    const int index = static_cast<int>(group);
    if (index < 0 || index >= kTipGroupCount) {
        return nullptr;
    }
    return &kTipGroupMeta[static_cast<std::size_t>(index)];
}

Reminder make_popup(const TipGroupMeta& meta, int start_index) {
    Reminder reminder;
    reminder.title = meta.title;

    std::wstring body;
    for (int i = 0; i < kTipsPerPopup && i < meta.line_count; ++i) {
        const int idx = wrap_index(start_index + i, meta.line_count);
        if (i > 0) {
            body += L'\n';
        }
        body += (i == 0) ? L"① " : L"② ";
        body += meta.lines[idx];
    }
    reminder.body = std::move(body);
    reminder.toast_image = meta.toast_image;
    return reminder;
}

std::optional<TipGroup> next_enabled_group(const Settings& settings, int start_cursor) {
    for (int offset = 0; offset < kTipGroupCount; ++offset) {
        const int raw = wrap_index(start_cursor + offset, kTipGroupCount);
        const auto group = static_cast<TipGroup>(raw);
        if (tip_group_enabled(settings, group)) {
            return group;
        }
    }
    return std::nullopt;
}

Reminder take_from_group(Settings& settings, TipGroup group) {
    const TipGroupMeta* meta = meta_for(group);
    if (meta == nullptr) {
        return Reminder{.title = L"健康建议", .body = L""};
    }
    const int start = settings.*(meta->next_index);
    Reminder reminder = make_popup(*meta, start);
    settings.*(meta->next_index) = wrap_index(start + kTipsPerPopup, meta->line_count);
    return reminder;
}

int half_hour_slot_key(const LocalTime& t) {
    return t.year * 1'000'000 + t.month * 10'000 + t.day * 100 + t.hour * 2 + (t.minute >= 30 ? 1 : 0);
}

std::optional<Reminder> take_screen_priority_tips(Settings& settings, int half_key, int& screen_priority_half_key) {
    if (!tip_group_enabled(settings, TipGroup::Screen)) {
        return std::nullopt;
    }
    if (half_key == screen_priority_half_key) {
        return std::nullopt;
    }
    screen_priority_half_key = half_key;
    Reminder reminder = take_from_group(settings, TipGroup::Screen);
    settings.tips_rotation_cursor =
        wrap_index(static_cast<int>(TipGroup::Screen) + 1, kTipGroupCount);
    save_settings(settings);
    return reminder;
}

}  // namespace

const wchar_t* tip_group_title(TipGroup group) {
    const TipGroupMeta* meta = meta_for(group);
    return meta != nullptr ? meta->title : L"健康建议";
}

bool tip_group_enabled(const Settings& settings, TipGroup group) {
    const TipGroupMeta* meta = meta_for(group);
    return meta != nullptr && settings.*(meta->enabled);
}

void set_tip_group_enabled(Settings& settings, TipGroup group, bool enabled) {
    const TipGroupMeta* meta = meta_for(group);
    if (meta != nullptr) {
        settings.*(meta->enabled) = enabled;
    }
}

std::optional<Reminder> take_next_rotating_tips(Settings& settings) {
    const auto group = next_enabled_group(settings, settings.tips_rotation_cursor);
    if (!group.has_value()) {
        return std::nullopt;
    }

    Reminder reminder = take_from_group(settings, *group);
    settings.tips_rotation_cursor =
        wrap_index(static_cast<int>(*group) + 1, kTipGroupCount);
    save_settings(settings);
    return reminder;
}

std::optional<Reminder> check_rotating_tips(Settings& settings,
                                            std::chrono::steady_clock::time_point last_shown,
                                            std::chrono::steady_clock::time_point now,
                                            int& screen_priority_half_key) {
    if (!settings.tips_rotation_auto || settings.tips_rotation_minutes <= 0) {
        return std::nullopt;
    }
    const auto need = std::chrono::minutes{settings.tips_rotation_minutes};
    if (now - last_shown < need) {
        return std::nullopt;
    }
    const LocalTime wall = local_time_now();
    const int half_key = half_hour_slot_key(wall);
    if (auto screen = take_screen_priority_tips(settings, half_key, screen_priority_half_key)) {
        return screen;
    }
    return take_next_rotating_tips(settings);
}