# health-advice-toast

Windows tray app that sends **health habit reminders** via native Toast notifications (中文界面：**健康建议**).

一个用 **现代 C++23** 写的 Win32 托盘小程序，也是给新手看的教学示例：文件少、注释多、不过度封装。

## 程序做什么

- 常驻系统托盘，没有主窗口
- **久坐**：连续使用电脑约 50 分钟后提醒出门活动；空闲约 5 分钟后重新计时
- **学习/爱好**：每天约 15:00 提醒一次
- **分组建议**：饮食、睡眠、体检预防、卫生习惯、情绪心理、健身减脂、用眼与久坐，通知标题标明分组
- **轮动提醒**：左键托盘或定时自动弹出，在已开启分组间轮询，每次两条；间隔可选 3～120 分钟，每个自然半小时优先展示用眼建议
- **早睡**：22:30 之后若仍在使用电脑，提醒一次早点休息
- 托盘左键：在已开启分组间轮动，每次两条建议
- 托盘右键：简约绿色自绘菜单，含 **立即换下一条**、**建议分组**（勾选开启）、**轮动提醒**（自动开关与间隔）、自启动、暂停、退出
- 通知使用 Windows Toast：开始菜单快捷方式登记 AppUserModelID，标题栏显示 logo 和「健康建议」；轮动建议按分组在正文下方显示配图（OpenMoji，见 `resources/toast-images/ATTRIBUTION.txt`）

配置文件（可手改）：`%APPDATA%\AimHighKeepOn\settings.ini`

```ini
sit_minutes=50
idle_reset_minutes=5
learn_hour=15
learn_minute=0
sleep_hour=22
sleep_minute=30
reminders_paused=false
tips_group_diet=true
tips_group_sleep=true
tips_group_checkup=true
tips_group_hygiene=true
tips_group_mood=true
tips_group_fitness=true
tips_group_screen=true
tips_rotation_auto=false
tips_rotation_minutes=60
tips_next_index_diet=0
tips_next_index_sleep=0
tips_next_index_checkup=0
tips_next_index_hygiene=0
tips_next_index_mood=0
tips_next_index_fitness=0
tips_next_index_screen=0
```

## 建议的阅读顺序

1. [`src/main.cpp`](src/main.cpp) — 程序入口、`WM_TIMER`、消息循环
2. [`src/tray.cpp`](src/tray.cpp) — `Shell_NotifyIcon`、托盘菜单、Windows Toast
3. [`src/identity.cpp`](src/identity.cpp) — 进程 AUMID、中文显示名、开始菜单快捷方式
4. [`src/menu.cpp`](src/menu.cpp) — 自绘右键菜单的窗口与输入
5. [`src/menu_draw.cpp`](src/menu_draw.cpp) — 圆角、阴影、绿色悬停与勾选
6. [`src/reminder.cpp`](src/reminder.cpp) — 久坐、学习、早睡提醒，以及空闲检测
7. [`src/tips.cpp`](src/tips.cpp) — 分组建议与轮动逻辑
8. [`src/autostart.cpp`](src/autostart.cpp) — 注册表 `Run` 键
9. [`src/settings.cpp`](src/settings.cpp) — 简单 `key=value` 读写

## 指针与内存约定（教学重点）

- 业务代码尽量用 **值类型**、`std::wstring`、`std::optional`、`std::chrono`，不用 `new` / `delete`。
- Win32 是 C 接口，调用时经常要写 `Shell_NotifyIcon(NIM_ADD, &nid)`：这里的 `&` 只是把**栈上局部变量**的地址传给系统，函数返回后这块内存就不再生效了；**不是**「用裸指针管理堆内存」。
- `HWND`、`HICON`、`HMENU` 是系统句柄，在创建它的函数里或 `WM_DESTROY` 里配对释放即可。
- 本项目没有堆上长期对象，因此**没有使用** `std::unique_ptr`；以后若扩展出真正的堆资源，再引入智能指针。

## 编译（Visual Studio 2026 + CMake）

需要已安装 **使用 C++ 的桌面开发**，并保证 `cmake` 在 PATH 中（或用「x64 Native Tools Command Prompt」）。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

生成的可执行文件：

`build/Release/AimHighKeepOn.exe`

运行后看任务栏托盘区（可能需要点 `^` 展开隐藏图标）。

## 排错

- **看不到图标**：Windows 11 可能把新图标放进「溢出」区域；检查是否被安全软件拦截。
- **气泡不弹出**：系统设置里通知权限要允许；托盘气泡在部分版本上展示较弱，但程序仍会写入托盘通知。
- **自启动无效**：不要移动 exe 后再依赖旧路径；移动后请重新勾选「开机自启动」。

## 参考

- [Microsoft NotificationIcon 示例](https://learn.microsoft.com/en-us/windows/win32/shell/samples-notificationicon)
- [通知区域](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)
- [《中国居民膳食指南（2022）》平衡膳食八准则](https://dg.cnsoc.org/article/04/J4-AsD_DR3OLQMnHG0-jZA.html)
- [世界卫生组织：身体活动建议](https://www.who.int/news-room/fact-sheets/detail/physical-activity)
- [世界卫生组织：健康饮食](https://www.who.int/news-room/fact-sheets/detail/healthy-diet)