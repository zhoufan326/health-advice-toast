#pragma once

#include <filesystem>
#include <string>

struct Settings {
    int sit_minutes = 50;
    int idle_reset_minutes = 5;
    int learn_hour = 15;
    int learn_minute = 0;
    int sleep_hour = 22;
    int sleep_minute = 30;
    bool reminders_paused = false;

    bool tips_group_diet = true;
    bool tips_group_sleep = true;
    bool tips_group_checkup = true;
    bool tips_group_hygiene = true;
    bool tips_group_mood = true;
    bool tips_group_fitness = true;
    bool tips_group_screen = true;
    bool tips_rotation_auto = false;
    int tips_rotation_minutes = 60;
    int tips_rotation_cursor = 0;

    int tips_next_index_diet = 0;
    int tips_next_index_sleep = 0;
    int tips_next_index_checkup = 0;
    int tips_next_index_hygiene = 0;
    int tips_next_index_mood = 0;
    int tips_next_index_fitness = 0;
    int tips_next_index_screen = 0;
};

std::filesystem::path settings_ini_path();

Settings load_settings();

void save_settings(const Settings& settings);