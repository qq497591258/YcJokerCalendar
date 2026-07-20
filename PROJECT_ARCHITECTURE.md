# YC知岁日历模块说明

## 程序入口与构建

- `CMakeLists.txt` 定义主程序、任务栏 Hook DLL、注入器、SQLite 和节假日数据库生成目标。
- `src/main.cpp` 创建应用核心并进入 Win32 消息循环。
- `build.bat` 配置 MSVC 环境、生成 Release 构建目录并输出可执行文件。
- `resources/` 存放版本资源、图标、皮肤、声音和节假日原始数据。

## 核心协调层

- `src/core/AppCore.cpp` 创建隐藏消息窗口，协调日历窗口、托盘菜单、快捷键、Hook 和退出流程。
- `src/core/SettingsManager.cpp` 读写用户配置，并向界面和 Hook 分发配置变更。
- `src/core/ReminderManager.cpp` 负责到期事件的定时检查和提醒触发。

## 任务栏时钟集成

- `hook/YcJokerHook.cpp` 是注入 `explorer.exe` 的 DLL，替换任务栏时钟文本并维护 DLL 到主程序的通信。
- `hook/YcJokerInjector.cpp` 负责加载、卸载和检查 Hook DLL 的注入状态。
- `src/utils/HookManager.cpp` 管理共享内存、命名管道与应用端低级鼠标钩子；通过 UI Automation 获取真实时钟按钮边界，避免截获系统图标输入。
- `hook/YcJokerHook.h` 定义跨进程共享的配置、事件、管道消息和标志位。

## 日历、事件与数据

- `src/ui/CalendarControl.cpp` 绘制月视图并处理日期选择。
- `src/ui/DateTimeBar.cpp` 显示当前日期、时间和农历信息。
- `src/ui/EventDialog.cpp` 和 `src/ui/EventListControl.cpp` 编辑、展示日程事件。
- `src/database/DatabaseManager.cpp` 管理 SQLite 连接和初始化。
- `src/database/EventDao.cpp` 提供事件的查询与持久化操作。
- `src/lunar/` 提供农历转换、节气、法定节假日及缓存能力。
- `tools/HolidayDbGenerator.cpp` 将 `resources/holiday_data/` 转换为离线 SQLite 节假日数据库。

## 同步与通用服务

- `src/sync/IcsParser.cpp` 和 `src/sync/IcsExporter.cpp` 处理 ICS 日历导入导出。
- `src/sync/SyncManager.cpp` 协调同步任务。
- `src/utils/GlobalHotkey.cpp` 注册全局快捷键。
- `src/utils/AutoStart.cpp` 管理开机启动。
- `src/utils/DateTimeFormatter.cpp` 格式化日期、时间和模板变量。

## 界面与皮肤

- `src/ui/MainWindow.cpp` 管理主日历窗口的位置、可见性和自动隐藏行为。
- `src/ui/TrayIcon.cpp` 创建上下文菜单并在菜单显示期间协调输入拦截状态。
- `skin/` 下的 XML 定义主窗口、事件编辑和设置对话框布局。
- `3rdparty/duilib/` 是静态链接的 UI 框架；本项目代码不应直接修改其无关实现。

## 测试

- `tests/` 包含农历、数据库、ICS 和 Hook 的独立测试目标。
- 任务栏交互变更应至少验证：时钟左右键、菜单关闭后的时钟点击、以及网络/音量/电源图标的原生交互。