#include "reminder.hpp"

#define NOMINMAX
#include <Windows.h>

#include <ctime>

namespace {

std::chrono::seconds idle_seconds() {
    LASTINPUTINFO info{};
    info.cbSize = sizeof(info);
    if (!GetLastInputInfo(&info)) {
        return std::chrono::seconds{0};
    }

    const DWORD tick = GetTickCount();
    const DWORD last = info.dwTime;
    const DWORD delta = tick >= last ? (tick - last) : 0;
    return std::chrono::seconds{static_cast<long long>(delta / 1000)};
}

bool past_time(const LocalTime& now, int hour, int minute) {
    if (now.hour > hour) {
        return true;
    }
    return now.hour == hour && now.minute >= minute;
}

bool in_learn_window(const LocalTime& now, const Settings& settings) {
    if (now.hour != settings.learn_hour) {
        return false;
    }
    return now.minute >= settings.learn_minute && now.minute < settings.learn_minute + 30;
}

}  // namespace

LocalTime local_time_now() {
    const std::time_t t = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &t);

    LocalTime result;
    result.year = local.tm_year + 1900;
    result.month = local.tm_mon + 1;
    result.day = local.tm_mday;
    result.hour = local.tm_hour;
    result.minute = local.tm_min;
    return result;
}

bool is_user_idle(std::chrono::seconds threshold) {
    return idle_seconds() >= threshold;
}

void reset_if_new_day(ReminderState& state, const LocalTime& now) {
    if (state.year == now.year && state.month == now.month && state.day == now.day) {
        return;
    }
    state.year = now.year;
    state.month = now.month;
    state.day = now.day;
    state.learn_sent_today = false;
    state.sleep_sent_today = false;
    state.sit_sent_this_session = false;
}

void update_activity_session(ReminderState& state, bool user_idle) {
    const auto now = std::chrono::steady_clock::now();

    if (user_idle) {
        if (state.tracking_active) {
            state.tracking_active = false;
            state.sit_sent_this_session = false;
        }
        return;
    }

    if (!state.tracking_active) {
        state.active_since = now;
        state.tracking_active = true;
        state.sit_sent_this_session = false;
    }
}

std::optional<Reminder> check_sit_break(const Settings& settings,
                                        const ReminderState& state,
                                        bool user_idle) {
    if (user_idle || state.sit_sent_this_session || !state.tracking_active) {
        return std::nullopt;
    }

    const auto elapsed = std::chrono::steady_clock::now() - state.active_since;
    const auto need = std::chrono::minutes{settings.sit_minutes};
    if (elapsed < need) {
        return std::nullopt;
    }

    return Reminder{
        .title = L"该起来活动一下",
        .body = L"你已经连续使用电脑一段时间了。\n出门走走，放松一下眼睛和身体吧。",
    };
}

std::optional<Reminder> check_learn_hobby(const Settings& settings,
                                            const LocalTime& now,
                                            ReminderState& state) {
    if (state.learn_sent_today) {
        return std::nullopt;
    }
    if (!in_learn_window(now, settings)) {
        return std::nullopt;
    }

    state.learn_sent_today = true;
    return Reminder{
        .title = L"学一点新东西",
        .body = L"花一点时间学习新技能，或尝试一个新爱好。\n让今天更有收获。",
    };
}

std::optional<Reminder> check_sleep(const Settings& settings,
                                      const LocalTime& now,
                                      ReminderState& state,
                                      bool user_idle) {
    if (state.sleep_sent_today || user_idle) {
        return std::nullopt;
    }
    if (!past_time(now, settings.sleep_hour, settings.sleep_minute)) {
        return std::nullopt;
    }

    state.sleep_sent_today = true;
    return Reminder{
        .title = L"早点休息",
        .body = L"时间不早了，先保存好工作。\n尽量今晚早点睡，明天会更有精神。",
    };
}

void mark_sit_reminded(ReminderState& state) {
    state.sit_sent_this_session = true;
}
