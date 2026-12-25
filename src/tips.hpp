#pragma once

#include "reminder.hpp"
#include "settings.hpp"

#include <chrono>
#include <optional>

// 可轮动建议分组；通用习惯拆成睡眠、体检预防、卫生、情绪四类
enum class TipGroup : int {
    Diet = 0,
    Sleep = 1,
    Checkup = 2,
    Hygiene = 3,
    Mood = 4,
    Fitness = 5,
    Screen = 6,
    Count = 7,
};

constexpr int kTipGroupCount = static_cast<int>(TipGroup::Count);

const wchar_t* tip_group_title(TipGroup group);

bool tip_group_enabled(const Settings& settings, TipGroup group);
void set_tip_group_enabled(Settings& settings, TipGroup group, bool enabled);

std::optional<Reminder> take_next_rotating_tips(Settings& settings);

std::optional<Reminder> check_rotating_tips(Settings& settings,
                                              std::chrono::steady_clock::time_point last_shown,
                                              std::chrono::steady_clock::time_point now,
                                              int& screen_priority_half_key);