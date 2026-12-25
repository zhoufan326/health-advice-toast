#pragma once

#include <filesystem>

// 未打包托盘程序的通知身份：与 VS Code / Cursor 相同，进程 AUMID + 开始菜单快捷方式。
void register_notification_identity();

const wchar_t* app_user_model_id();
const wchar_t* app_display_name();

std::filesystem::path exe_path();
