#include "settings.hpp"

#include <cstdlib>
#include <fstream>

namespace {

void trim(std::wstring& s) {
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L' ' || s.back() == L'\t')) {
        s.pop_back();
    }
    std::size_t i = 0;
    while (i < s.size() && (s[i] == L' ' || s[i] == L'\t')) {
        ++i;
    }
    if (i > 0) {
        s.erase(0, i);
    }
}

bool parse_bool(const std::wstring& v, bool& out) {
    if (v == L"1" || v == L"true" || v == L"True" || v == L"yes") {
        out = true;
        return true;
    }
    if (v == L"0" || v == L"false" || v == L"False" || v == L"no") {
        out = false;
        return true;
    }
    return false;
}

bool parse_int(const std::wstring& v, int& out) {
    wchar_t* end = nullptr;
    const long n = wcstol(v.c_str(), &end, 10);
    if (end == v.c_str() || *end != L'\0') {
        return false;
    }
    out = static_cast<int>(n);
    return true;
}

int remap_legacy_rotation_cursor(int cursor) {
    // 旧版 4 组：饮食、健康、健身、用眼 → 新版第 2、3 组改为健身(5)、用眼(6)
    switch (cursor) {
        case 2:
            return 5;
        case 3:
            return 6;
        default:
            return cursor;
    }
}

struct IntField {
    const wchar_t* key;
    int Settings::* member;
};

struct BoolField {
    const wchar_t* key;
    bool Settings::* member;
};

constexpr IntField kIntFields[] = {
    {L"sit_minutes", &Settings::sit_minutes},
    {L"idle_reset_minutes", &Settings::idle_reset_minutes},
    {L"learn_hour", &Settings::learn_hour},
    {L"learn_minute", &Settings::learn_minute},
    {L"sleep_hour", &Settings::sleep_hour},
    {L"sleep_minute", &Settings::sleep_minute},
    {L"tips_rotation_minutes", &Settings::tips_rotation_minutes},
    {L"tips_rotation_cursor", &Settings::tips_rotation_cursor},
    {L"tips_next_index_diet", &Settings::tips_next_index_diet},
    {L"tips_next_index_sleep", &Settings::tips_next_index_sleep},
    {L"tips_next_index_checkup", &Settings::tips_next_index_checkup},
    {L"tips_next_index_hygiene", &Settings::tips_next_index_hygiene},
    {L"tips_next_index_mood", &Settings::tips_next_index_mood},
    {L"tips_next_index_fitness", &Settings::tips_next_index_fitness},
    {L"tips_next_index_screen", &Settings::tips_next_index_screen},
};

constexpr BoolField kBoolFields[] = {
    {L"reminders_paused", &Settings::reminders_paused},
    {L"tips_group_diet", &Settings::tips_group_diet},
    {L"tips_group_sleep", &Settings::tips_group_sleep},
    {L"tips_group_checkup", &Settings::tips_group_checkup},
    {L"tips_group_hygiene", &Settings::tips_group_hygiene},
    {L"tips_group_mood", &Settings::tips_group_mood},
    {L"tips_group_fitness", &Settings::tips_group_fitness},
    {L"tips_group_screen", &Settings::tips_group_screen},
    {L"tips_rotation_auto", &Settings::tips_rotation_auto},
};

}  // namespace

std::filesystem::path settings_ini_path() {
    wchar_t* appdata_raw = nullptr;
    std::size_t len = 0;
    _wdupenv_s(&appdata_raw, &len, L"APPDATA");
    const wchar_t* appdata = appdata_raw;
    std::filesystem::path base;
    if (appdata != nullptr && appdata[0] != L'\0') {
        base = std::filesystem::path(appdata) / L"AimHighKeepOn";
    } else {
        base = std::filesystem::path(L".") / L"AimHighKeepOn";
    }
    free(appdata_raw);
    return base / L"settings.ini";
}

Settings load_settings() {
    Settings s;
    const auto path = settings_ini_path();
    std::wifstream in(path);
    if (!in) {
        return s;
    }

    bool saw_legacy_health_group = false;
    bool saw_split_health_group = false;
    bool legacy_health_value = true;

    std::wstring line;
    while (std::getline(in, line)) {
        trim(line);
        if (line.empty() || line[0] == L'#') {
            continue;
        }
        const auto eq = line.find(L'=');
        if (eq == std::wstring::npos) {
            continue;
        }
        std::wstring key = line.substr(0, eq);
        std::wstring value = line.substr(eq + 1);
        trim(key);
        trim(value);

        int n = 0;
        bool b = false;
        bool matched = false;
        for (const IntField& field : kIntFields) {
            if (key == field.key && parse_int(value, n)) {
                s.*(field.member) = n;
                matched = true;
                break;
            }
        }
        if (!matched) {
            for (const BoolField& field : kBoolFields) {
                if (key == field.key && parse_bool(value, b)) {
                    s.*(field.member) = b;
                    if (key == L"tips_group_sleep" || key == L"tips_group_checkup" ||
                        key == L"tips_group_hygiene" || key == L"tips_group_mood") {
                        saw_split_health_group = true;
                    }
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            continue;
        }
        if (key == L"diet_next_index" && parse_int(value, n)) {
            s.tips_next_index_diet = n;
        } else if (key == L"tips_group_health" && parse_bool(value, b)) {
            saw_legacy_health_group = true;
            legacy_health_value = b;
        } else if (key == L"tips_next_index_health" && parse_int(value, n)) {
            s.tips_next_index_sleep = n;
        }
    }

    if (saw_legacy_health_group && !saw_split_health_group) {
        s.tips_group_sleep = legacy_health_value;
        s.tips_group_checkup = legacy_health_value;
        s.tips_group_hygiene = legacy_health_value;
        s.tips_group_mood = legacy_health_value;
        s.tips_rotation_cursor = remap_legacy_rotation_cursor(s.tips_rotation_cursor);
    }

    return s;
}

void save_settings(const Settings& settings) {
    const auto path = settings_ini_path();
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    const auto tmp = path.wstring() + L".tmp";
    {
        std::wofstream out(tmp, std::ios::trunc);
        if (!out) {
            return;
        }

        out << L"# AimHighKeepOn settings\n";
        for (const IntField& field : kIntFields) {
            out << field.key << L"=" << settings.*(field.member) << L"\n";
        }
        for (const BoolField& field : kBoolFields) {
            out << field.key << L"=" << (settings.*(field.member) ? L"true" : L"false") << L"\n";
        }
    }

    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::copy_file(tmp, path, std::filesystem::copy_options::overwrite_existing, ec);
        std::filesystem::remove(tmp, ec);
    }
}
