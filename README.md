# WinCal

Windows 桌面日历应用 — 替代 Windows 右下角系统日历

## 功能特性

- 📅 月历网格视图 + 日期导航
- 🕐 实时时钟 + 农历/节气/节日显示
- 📝 事件管理（增删改查 + 重复事件）
- 🔔 事件提醒 + 系统通知
- 📋 每日便签 + 自动保存
- 🖥️ 系统托盘集成
- ⌨️ 全局热键呼出
- 🚀 开机自启动
- 🎨 深色/浅色主题 + Win11 风格
- ☁️ ICS 导入导出

## 技术栈

- **语言**: C++17
- **框架**: Qt 6
- **构建**: CMake 3.20+
- **数据库**: SQLite
- **平台**: Windows 10/11

## 构建说明

### 前置条件

- CMake 3.20+
- Qt 6.x (Widgets, Network, Sql 模块)
- Visual Studio 2019+ (或 MinGW)
- C++17 编译器

### 编译

```bash
# 配置
cmake -B build -DCMAKE_PREFIX_PATH=<Qt6安装路径> -G "Visual Studio 17 2022"

# 编译
cmake --build build --config Release
```

### 运行

```bash
./build/Release/WinCal.exe
```

## 项目结构

```
WinCal/
├── CMakeLists.txt          # CMake 构建配置
├── README.md
├── include/                # 头文件
│   ├── core/               # 核心逻辑
│   ├── ui/                 # UI 组件
│   ├── models/             # 数据模型
│   ├── database/           # 数据库层
│   ├── lunar/              # 农历算法
│   ├── utils/              # 工具类
│   └── sync/               # 同步模块
├── src/                    # 源文件
│   ├── main.cpp
│   ├── core/
│   ├── ui/
│   ├── models/
│   ├── database/
│   ├── lunar/
│   ├── utils/
│   └── sync/
├── resources/              # 资源文件
│   ├── resources.qrc
│   ├── icons/
│   ├── qss/                # 样式表
│   └── sounds/
├── translations/           # 国际化
└── tests/                  # 测试
```

## 快捷键

| 快捷键 | 功能 |
|--------|------|
| Win+C  | 显示/隐藏日历 |
| ←/→    | 前一天/后一天 |
| ↑/↓    | 前一周/后一周 |
| Home   | 回到今天 |
| PgUp/PgDn | 上月/下月 |

## 版本

- v0.1.0 - 初始版本

## 许可证

MIT License
