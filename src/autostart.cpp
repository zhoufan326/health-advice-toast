#include "autostart.hpp"

#include "identity.hpp"

#define NOMINMAX
#include <Windows.h>

#include <string>

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kLegacyValueName[] = L"AimHighKeepOn";

bool run_value_matches_exe(HKEY key, const wchar_t* value_name) {
    wchar_t data[MAX_PATH]{};
    DWORD type = 0;
    DWORD size = sizeof(data);
    const LSTATUS st = RegQueryValueExW(key, value_name, nullptr, &type, reinterpret_cast<LPBYTE>(data), &size);
    if (st != ERROR_SUCCESS || type != REG_SZ) {
        return false;
    }
    const auto exe = exe_path();
    return !exe.empty() && std::wstring(data) == exe.wstring();
}

}  // namespace

bool autostart_is_enabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }

    const bool enabled =
        run_value_matches_exe(key, app_display_name()) || run_value_matches_exe(key, kLegacyValueName);
    RegCloseKey(key);
    return enabled;
}

bool autostart_set_enabled(bool enabled) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
        return false;
    }

    bool ok = false;
    if (enabled) {
        const auto exe = exe_path();
        if (!exe.empty()) {
            const std::wstring path = exe.wstring();
            const DWORD bytes = static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t));
            ok = RegSetValueExW(key, app_display_name(), 0, REG_SZ, reinterpret_cast<const BYTE*>(path.c_str()),
                                bytes) == ERROR_SUCCESS;
            RegDeleteValueW(key, kLegacyValueName);
        }
    } else {
        const bool removed_new = RegDeleteValueW(key, app_display_name()) == ERROR_SUCCESS ||
                                 RegDeleteValueW(key, app_display_name()) == ERROR_FILE_NOT_FOUND;
        const bool removed_old = RegDeleteValueW(key, kLegacyValueName) == ERROR_SUCCESS ||
                                 RegDeleteValueW(key, kLegacyValueName) == ERROR_FILE_NOT_FOUND;
        ok = removed_new && removed_old;
    }

    RegCloseKey(key);
    return ok;
}
