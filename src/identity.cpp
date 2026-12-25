#include "identity.hpp"

#define NOMINMAX
#include <Windows.h>
#include <objidl.h>
#include <propkey.h>
#include <propvarutil.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <gdiplus.h>

#include <string>
#include <vector>

namespace {

constexpr wchar_t kAppUserModelId[] = L"AimHigh.KeepOn.HealthTips";
constexpr wchar_t kDisplayName[] = L"健康建议";
constexpr wchar_t kAumidKey[] = L"Software\\Classes\\AppUserModelId\\AimHigh.KeepOn.HealthTips";

bool png_encoder_clsid(CLSID* clsid) {
    UINT count = 0;
    UINT bytes = 0;
    Gdiplus::GetImageEncodersSize(&count, &bytes);
    if (bytes == 0) {
        return false;
    }
    std::vector<BYTE> storage(bytes);
    auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(storage.data());
    Gdiplus::GetImageEncoders(count, bytes, codecs);
    for (UINT i = 0; i < count; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            *clsid = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

std::filesystem::path appdata_dir() {
    wchar_t appdata[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH) == 0) {
        return std::filesystem::path(L".") / L"AimHighKeepOn";
    }
    return std::filesystem::path(appdata) / L"AimHighKeepOn";
}

std::filesystem::path save_icon_png(int resource_id, int size, const wchar_t* filename) {
    const auto dir = appdata_dir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto png_path = dir / filename;

    HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                               MAKEINTRESOURCEW(resource_id),
                                               IMAGE_ICON,
                                               size,
                                               size,
                                               LR_DEFAULTCOLOR));
    std::filesystem::path saved;
    if (icon != nullptr) {
        Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromHICON(icon);
        CLSID clsid{};
        if (bitmap != nullptr && png_encoder_clsid(&clsid) &&
            bitmap->Save(png_path.c_str(), &clsid, nullptr) == Gdiplus::Ok) {
            saved = png_path;
        }
        delete bitmap;
        DestroyIcon(icon);
    }
    return saved;
}

void write_aumid_registry(const std::wstring& icon_uri) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kAumidKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return;
    }

    RegSetValueExW(key,
                   L"DisplayName",
                   0,
                   REG_SZ,
                   reinterpret_cast<const BYTE*>(kDisplayName),
                   static_cast<DWORD>((wcslen(kDisplayName) + 1) * sizeof(wchar_t)));

    if (!icon_uri.empty()) {
        RegSetValueExW(key,
                       L"IconUri",
                       0,
                       REG_SZ,
                       reinterpret_cast<const BYTE*>(icon_uri.c_str()),
                       static_cast<DWORD>((icon_uri.size() + 1) * sizeof(wchar_t)));
    }

    const DWORD show = 1;
    RegSetValueExW(key, L"ShowInSettings", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&show), sizeof(show));
    RegCloseKey(key);
}

void ensure_start_menu_shortcut() {
    wchar_t appdata[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH) == 0) {
        return;
    }

    std::wstring shortcut = appdata;
    shortcut += L"\\Microsoft\\Windows\\Start Menu\\Programs\\";
    shortcut += kDisplayName;
    shortcut += L".lnk";

    const auto exe = exe_path();
    if (exe.empty()) {
        return;
    }

    IShellLinkW* link = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) {
        link->SetPath(exe.c_str());
        link->SetIconLocation(exe.c_str(), 0);
        link->SetDescription(kDisplayName);

        IPropertyStore* store = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&store)))) {
            PROPVARIANT value;
            if (SUCCEEDED(InitPropVariantFromString(kAppUserModelId, &value))) {
                store->SetValue(PKEY_AppUserModel_ID, value);
                store->Commit();
                PropVariantClear(&value);
            }
            store->Release();
        }

        IPersistFile* file = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
            file->Save(shortcut.c_str(), TRUE);
            file->Release();
        }
        link->Release();
    }
}

}  // namespace

const wchar_t* app_user_model_id() {
    return kAppUserModelId;
}

const wchar_t* app_display_name() {
    return kDisplayName;
}

std::filesystem::path exe_path() {
    std::wstring buffer(MAX_PATH, L'\0');
    const DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (len == 0 || len >= buffer.size()) {
        return {};
    }
    buffer.resize(len);
    return buffer;
}

void register_notification_identity() {
    SetCurrentProcessExplicitAppUserModelID(kAppUserModelId);
    const auto logo = save_icon_png(1, 64, L"notify-logo.png");
    write_aumid_registry(logo.empty() ? exe_path().wstring() : logo.wstring());
    ensure_start_menu_shortcut();
}
