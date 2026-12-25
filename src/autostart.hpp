#pragma once

bool autostart_is_enabled();

// 写入/删除当前用户 Run 键，不需要管理员权限
bool autostart_set_enabled(bool enabled);