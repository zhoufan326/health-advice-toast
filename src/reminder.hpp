#pragma once

#include "settings.hpp"

#include <chrono>
#include <optional>
#include <string>

struct Reminder {
    std::wstring title;
    std::wstring body;
    std::wstring toast_image;
};

struct ReminderState {
    int year = 0;
    int month = 0;
    int day = 0;

    bool learn_sent_today = false;
    bool sleep_sent_today = false;
    bool sit_sent_this_session = false;

    std::chrono::steady_clock::time_point active_since{std::chrono::steady_clock::now()};
    bool tracking_active = true;
};

struct LocalTime {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
};

LocalTime local_time_now();

bool is_user_idle(std::chrono::seconds threshold);

void reset_if_new_day(ReminderState& state, const LocalTime& now);

void update_activity_session(ReminderState& state, bool user_idle);

std::optional<Reminder> check_sit_break(const Settings& settings,
                                        const ReminderState& state,
                                        bool user_idle);

std::optional<Reminder> check_learn_hobby(const Settings& settings,
                                            const LocalTime& now,
                                            ReminderState& state);

std::optional<Reminder> check_sleep(const Settings& settings,
                                      const LocalTime& now,
                                      ReminderState& state,
                                      bool user_idle);

void mark_sit_reminded(ReminderState& state);
