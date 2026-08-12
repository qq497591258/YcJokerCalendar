# YC知岁日历

YC知岁日历是一个 Windows 桌面日历。它提供月历、农历、节假日、日程和便签，并可选地通过 Hook 自定义任务栏右下角时钟的显示格式。

## 功能

- 月历视图：支持按月浏览、年份和月份两级选择、返回今天以及前后翻月。
- 日期信息：显示农历、节气、传统节日和法定节假日；法定休息日显示“休”标记。
- 日程与便签：按日期保存日程、提醒和便签内容。
- 格式模板：可配置日历顶部与任务栏时钟的时间、日期、农历文本。
- 系统集成：支持全局热键、开机自启、托盘菜单和任务栏时钟区域点击。
- 任务栏时钟 Hook：可将 `YcJokerHook.dll` 注入 `explorer.exe`，替换时钟文本格式；退出时协作卸载 Hook，尽量恢复 Explorer 原有状态。
- 本地数据：使用 SQLite 数据库保存日程、便签和节假日缓存；支持 ICS 导入和导出。

## 运行环境

- Windows 10 或 Windows 11，64 位。
- Visual Studio Build Tools 2022，安装“使用 C++ 的桌面开发”工作负载。
- CMake 3.20 或更高版本。
- Ninja。

项目使用 C++17、Win32 API、DuiLib、SQLite3 和 MinHook。所有主程序第三方源码位于 `3rdparty/`，构建和运行主程序不需要安装 Qt。

构建结果会包含预置的 `ycjoker.db`，内含 2007 至 2026 年中国法定节假日和调休工作日数据；程序仍会在后台更新当年及未来年度的安排。基础数据来自 [holiday-cn](https://github.com/NateScarlet/holiday-cn)（MIT License），许可证副本位于 `resources/holiday_data/LICENSE.holiday-cn.txt`。

> `tests/` 仍保留旧的 Qt 测试配置，当前不属于主程序构建流程；若要单独维护这些测试，需要额外安装 Qt 6 并完成测试代码迁移。

## 构建

首次克隆仓库时，请同时获取第三方子模块：

```bat
git clone --recurse-submodules https://github.com/qq497591258/YcJokerCalendar.git
```

若已完成普通克隆，请在项目根目录执行 `git submodule update --init --recursive`。

在项目根目录运行：

```bat
build.bat
```

构建脚本会：

1. 检查 CMake 并配置 MSVC 环境。
2. 停止正在运行的日历程序，并尝试安全卸载旧 Hook DLL。
3. 删除并重新创建 `build-release/`。
4. 使用 CMake 和 Ninja 配置、编译项目。
5. 输出以下主要文件：

```text
build-release/
  YcJokerCalendar.exe
  YcJokerHook.dll
  YcJokerInjector.exe
  skin/
```

也可以在已配置 MSVC 环境的命令行中手动构建：

```bat
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

运行主程序：

```bat
build-release\YcJokerCalendar.exe
```

`build.bat` 在 Hook DLL 无法卸载时可能重启 Explorer，以释放被加载的 DLL；执行前请保存正在进行的文件操作。

## 使用

### 日历

- 点击月份标题进入月份选择。
- 在月份选择中再次点击年份标题进入年份选择。
- 年份选择页左右箭头每次翻动 12 年；选定年份后回到月份选择，选定月份后显示对应月历。
- 今天使用蓝色圆形背景；选择其他日期时使用灰色圆形描边。

### 热键和设置

- 默认全局热键：`Ctrl+Alt+D`。
- 可在设置中配置每周起始日、农历和节假日显示、开机自启、热键、日期格式和 Hook 行为。

### 任务栏 Hook

主程序启动时会尝试将 Hook DLL 注入 `explorer.exe`。权限不足导致的注入失败是非致命的：日历主功能仍可使用，但任务栏时钟文本替换可能不可用。

`YcJokerInjector.exe` 位于构建输出目录，可手动管理 Hook：

```bat
cd build-release
YcJokerInjector.exe status
YcJokerInjector.exe install
YcJokerInjector.exe uninstall
```

注入或卸载 Explorer 中的 DLL 通常需要管理员权限。

## 节假日数据

法定节假日通过 `https://api.jiejiariapi.com/v1/holidays/{year}` 获取并缓存在 SQLite 中。

- 启动时校验当年数据；12 月额外校验下一年数据。
- 另行补齐 2007 年起至上一年的缺失历史数据。
- 已同步年份记录在数据库中，不会重复下载。
- 无网络、服务端错误或接口限流时，本轮更新会停止，不影响本地日历和已缓存数据。

## 农历信息缓存脚本（真实数据）

本项目使用 `tools/sync_lunar_info_cache.py` 离线抓取/更新农历扩展字段，写入数据库中的 `lunar_info_cache` 表，用于日历主界面的“农历详情”展示。

示例命令（默认使用 120 次/分钟频控、2007-01-01 至 2026-12-31，并支持断点续跑）：

```bat
python tools/sync_lunar_info_cache.py ^
  --id <你的接口盒子ID> ^
  --key <你的接口盒子KEY> ^
  --db build-release\ycjoker.db ^
  --start 2007-01-01 ^
  --end 2026-12-31 ^
  --qpm 120
```

参数说明：

- `--id`：接口盒子账号 `id`
- `--key`：接口盒子账号 `key`
- `id`/`key` 请仅在运行时通过参数传入，不要写入仓库或提交历史。
- `--db`：目标 SQLite 文件，建议指向 `build-release\\ycjoker.db`
- `--start` / `--end`：抓取日期区间（`YYYY-MM-DD`）
- `--qpm`：每分钟最大请求次数（默认 `120`）
- `--timeout`：单次请求超时秒数（默认 `20`）
- `--max-retries`：失败重试次数（默认 `6`）
- `--resume`：默认开启，开启断点续跑；可用 `--no-resume` 关闭
- `--force-update`：已有数据仍重新请求并覆盖
- `--log-every`：每隔 N 条输出一次进度日志（默认 `1`）

同步完成后，启动主程序会自动读取数据库中的缓存；若对应日期无数据，则农历详情显示为空并回退为简短文本。

## 数据文件

运行后，主程序同目录会生成：

```text
settings.ini       # 用户设置
ycjoker.db         # SQLite 数据库
ycjoker.db-wal     # SQLite WAL 日志（运行期间可能存在）
ycjoker.db-shm     # SQLite 共享内存文件（运行期间可能存在）
```

备份数据时，请先退出程序，再同时备份 `settings.ini`、`ycjoker.db`、`ycjoker.db-wal` 和 `ycjoker.db-shm`（若后两者存在）。

## 格式变量

设置中的格式模板支持以下变量：

| 变量 | 含义 |
| --- | --- |
| `%时间%` | `HH:MM` 时间 |
| `%时间秒%` | `HH:MM:SS` 时间 |
| `%时%` / `%时2%` | 小时 / 补零小时 |
| `%分%` / `%分2%` | 分钟 / 补零分钟 |
| `%日期%` | `YYYY年M月D日` |
| `%年%`、`%月%`、`%月2%`、`%日%`、`%日2%` | 日期组成部分 |
| `%星期%` | 星期文本 |
| `%农历%`、`%农历年%`、`%农历月%`、`%农历日%` | 农历信息 |
| `%生肖%` | 生肖 |
| `%节气%` | 当天节气，无节气时为空 |
| `%节日%` | 当天节日，无节日时为空 |

## 项目结构

```text
WinCal/
  src/                 # 主程序实现
  include/             # 主程序头文件
  hook/                # Explorer Hook DLL 与注入器
  skin/                # DuiLib XML 界面定义
  resources/           # 图标、版本资源和可选资源
  3rdparty/            # DuiLib、MinHook、SQLite3 源码
  build.bat            # 一键 Release 构建
  BUILD_GUIDE.md       # 构建环境说明
```
