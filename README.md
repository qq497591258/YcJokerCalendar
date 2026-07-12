# YC知岁日历 (YcJokerCalendar)

> 一款 Windows 桌面日历应用 — 替代 Windows 右下角系统时钟与日历

<p align="center">
  <strong>YC知岁日历</strong> — 知岁月之流转，岁岁皆可知
</p>

---

## ✨ 功能特性

### 🕐 任务栏时钟替换
- **Hook 注入**：自动替换 Windows 任务栏右下角时钟显示
- **自定义模板**：支持 `%variable%` 模板语法，自由定义时间/日期/农历显示格式
- **左键弹出日历**：左键点击任务栏时钟区域弹出日历主界面
- **右键弹出菜单**：右键点击任务栏时钟区域弹出托盘菜单
- **退出自动还原**：退出程序时自动卸载 Hook，恢复系统时钟样式
- **强制秒级刷新**：可选开启每秒刷新时钟显示

### 📅 日历功能
- 月历网格视图 + 日期导航
- 农历 / 节气 / 传统节日显示
- 事件管理（增删改查 + 重复事件）
- 事件提醒 + 系统通知
- 每日便签 + 自动保存

### 🖥️ 系统集成
- 系统托盘集成，最小化到托盘
- 全局热键呼出（默认 Win+C）
- 开机自启动
- 深色 / 浅色主题 + Windows 11 风格

### ☁️ 数据同步
- ICS 日历文件导入导出
- SQLite 本地存储

---

## 🎯 模板变量

任务栏时钟显示支持以下模板变量（灵感来自 Windhawk Taskbar Clock Customization）：

| 变量 | 说明 | 示例 |
|------|------|------|
| `%time%` | 24小时制时间 | `14:30` |
| `%time12%` | 12小时制时间 | `2:30 PM` |
| `%time_h%` | 小时（补零） | `14` |
| `%time_m%` | 分钟（补零） | `30` |
| `%time_s%` | 秒（补零） | `45` |
| `%date%` | 完整日期 | `2024年6月24日` |
| `%date_short%` | 短日期 | `6/24` |
| `%date_iso%` | ISO 日期 | `2024-06-24` |
| `%year%` | 年 | `2024` |
| `%month%` / `%month_padded%` | 月 | `6` / `06` |
| `%day%` / `%day_padded%` | 日 | `24` / `24` |
| `%weekday%` | 星期 | `周一` |
| `%weekday_num%` | 星期数字（1-7） | `1` |
| `%lunar_date%` | 农历完整日期 | `甲辰年 五月十九` |
| `%lunar_year%` | 农历年 | `甲辰年` |
| `%lunar_month%` | 农历月 | `五月` |
| `%lunar_day%` | 农历日 | `十九` |
| `%lunar_zodiac%` | 生肖 | `龙` |
| `%newline%` / `%n%` | 换行 | — |

**默认模板示例**：
- 时间行：`%time%`
- 日期行：`%date% %weekday%`
- 农历行：`%lunar_date%`

---

## 🛠️ 技术栈

| 技术 | 说明 |
|------|------|
| **语言** | C++17 |
| **框架** | Qt 6 (Widgets, Network, Sql) |
| **构建** | CMake 3.20+ |
| **数据库** | SQLite |
| **Hook** | MinHook (API Hook) + SetWindowSubclass (窗口子类化) |
| **平台** | Windows 10/11 |

---

## 📦 构建说明

### 前置条件

- CMake 3.20+
- Qt 6.x（Widgets, Network, Sql 模块）
- Visual Studio 2019+ Build Tools（MSVC 编译器）
- C++17 编译器

### 快速构建

```bash
# 使用构建脚本（推荐）
build.bat

# 或手动构建
cmake -B build -DCMAKE_PREFIX_PATH=<Qt6安装路径> -G Ninja
cmake --build build --config Release
```

### 运行

```bash
./build/YcJokerCalendar.exe
```

---

## 📁 项目结构

```
YcJokerCalendar/
├── CMakeLists.txt              # CMake 构建配置
├── README.md                   # 项目说明
├── BUILD_GUIDE.md              # 详细构建指南
├── build.bat                   # 一键构建脚本
├── setup_env.bat               # 环境安装助手
├── installer.nsi               # NSIS 安装脚本
├── include/                    # 头文件
│   ├── core/                   # 核心逻辑（AppCore, Settings, Reminder）
│   ├── ui/                     # UI 组件（MainWindow, Calendar, Dialog）
│   ├── models/                 # 数据模型（CalendarModel, Event）
│   ├── database/               # 数据库层（DatabaseManager, EventDao）
│   ├── lunar/                  # 农历算法（LunarConverter, SolarTerms, Holidays）
│   ├── utils/                  # 工具类（HookManager, AutoStart, GlobalHotkey）
│   └── sync/                   # 同步模块（IcsParser, IcsExporter, SyncManager）
├── src/                        # 源文件
│   ├── main.cpp                # 程序入口
│   ├── core/                   # 核心逻辑实现
│   ├── ui/                     # UI 实现
│   ├── models/                 # 模型实现
│   ├── database/               # 数据库实现
│   ├── lunar/                  # 农历算法实现
│   ├── utils/                  # 工具实现
│   └── sync/                   # 同步实现
├── hook/                       # Hook DLL + 注入器
│   ├── YcJokerHook.h            # Hook 共享头文件（共享内存结构、命名事件定义）
│   ├── YcJokerHook.cpp          # Hook DLL 实现（API Hook + 时钟窗口子类化）
│   └── YcJokerInjector.cpp      # DLL 注入器（注入/卸载 explorer.exe）
├── 3rdparty/                   # 第三方库
│   └── minhook/                # MinHook（API Hook 框架）
├── resources/                  # 资源文件
│   ├── app.rc                  # Windows 版本信息
│   ├── version.h.in            # 版本号模板
│   ├── icons/                  # 图标
│   ├── qss/                    # 样式表（dark.qss, light.qss）
│   └── sounds/                 # 提示音
├── translations/               # 国际化
└── tests/                      # 单元测试
```

---

## ⌨️ 快捷键

| 快捷键 | 功能 |
|--------|------|
| Win+C | 显示/隐藏日历 |
| ←/→ | 前一天/后一天 |
| ↑/↓ | 前一周/后一周 |
| Home | 回到今天 |
| PgUp/PgDn | 上月/下月 |

---

## 🔧 系统时钟 Hook 工作原理

```mermaid
sequenceDiagram
    participant App as YcJokerCalendar
    participant SM as 共享内存
    participant DLL as YcJokerHook.dll
    participant TB as 任务栏时钟

    App->>SM: 创建共享内存，写入模板配置
    App->>DLL: 通过注入器注入到 explorer.exe
    DLL->>TB: Hook GetTimeFormatEx/GetDateFormatEx
    DLL->>TB: SetWinEventHook 监控日历弹窗
    TB->>DLL: 时钟刷新时调用 Hook 函数
    DLL->>SM: 读取模板配置
    DLL->>TB: 返回自定义格式字符串

    Note over TB,DLL: 左键点击时钟
    TB->>DLL: Windows 日历弹窗出现
    DLL->>DLL: 检测 Xaml_WindowedPopupClass SHOW
    DLL->>DLL: 关闭日历弹窗 (ESC)
    DLL->>App: SetEvent(YcJokerClockClicked)
    App->>App: 检查 WH_MOUSE_LL 右键标志
    App->>App: 无右键 → 弹出日历主窗口

    Note over TB,DLL: 右键点击时钟
    TB->>DLL: Windows 日历弹窗出现
    DLL->>App: SetEvent(YcJokerClockClicked)
    App->>App: WH_MOUSE_LL 检测到右键
    App->>App: 弹出右键菜单

    Note over App,DLL: 退出程序
    App->>SM: 清除 ENABLED 标志（恢复系统样式）
    App->>DLL: 卸载 Hook DLL
    TB->>TB: 恢复系统默认时钟显示
```

---

## 📋 版本

- **v0.2.0** — 功能增强
  - 左键/右键点击时钟区分（左键弹出日历，右键弹出菜单）
  - 退出时自动还原系统时钟样式
  - 设置面板分页签展示（日历/外观/系统/提醒/格式/Hook）
- **v0.1.0** — 初始版本
  - 月历视图 + 农历/节气/节日
  - 事件管理 + 提醒
  - 系统托盘 + 全局热键
  - 任务栏时钟 Hook 替换
  - 点击时钟弹出日历
  - ICS 导入导出
  - 深色/浅色主题

---

## 📄 许可证

MIT License

---

<p align="center">
  Made with ❤️ by <a href="https://github.com/YcJoker">YcJoker</a>
</p>
