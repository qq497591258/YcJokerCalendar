# YC知岁日历 构建指南

## 技术栈

- **UI 框架**: duilib (DirectUI, 内置 `3rdparty/duilib/`)
- **数据库**: SQLite3 (内置 `3rdparty/sqlite3/`)
- **Hook**: MinHook (内置 `3rdparty/minhook/`)
- **编译器**: MSVC 2022 (C++17)
- **构建系统**: CMake 3.20+ / Ninja

> 无需安装 Qt，所有依赖库已内置。

## 前置条件

你需要安装以下 2 个工具（必须手动安装，无法自动完成）：

### 1. Visual Studio Build Tools 2022（约 6GB）

1. 访问 https://visualstudio.microsoft.com/zh-hans/visual-cpp-build-tools/
2. 点击 "下载 Build Tools"
3. 运行安装程序
4. 勾选 **"使用 C++ 的桌面开发"** 工作负载
5. 点击安装，等待完成

### 2. CMake（约 50MB，VS Build Tools 可能已自带）

1. 访问 https://cmake.org/download/
2. 下载 `cmake-x.xx.x-windows-x86_64.msi`
3. 安装时**务必勾选 "Add CMake to system PATH for all users"**

---

## 快速编译

安装完成后，按以下步骤编译：

### 方法一：使用一键脚本

双击运行 `build.bat`

### 方法二：手动编译

1. 打开 **"x64 Native Tools Command Prompt for VS 2022"**
   （从开始菜单搜索，这是 VS 自带的命令行工具）

2. 进入项目目录：
   ```cmd
   cd /d E:\Desktop\WinCal
   ```

3. 配置 CMake：
   ```cmd
   cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
   ```

4. 编译：
   ```cmd
   cd build-release
   ninja
   ```

5. 运行：
   ```cmd
   YcJokerCalendar.exe
   ```

---

## 常见问题

### Q: cmake 报错找不到 duilib 或 sqlite3
**A:** 确保 `3rdparty/duilib/` 和 `3rdparty/sqlite3/` 目录存在且包含源文件

### Q: 编译报错 "cl.exe 不是内部命令"
**A:** 需要在 VS 的 x64 命令行中编译，不要用普通 cmd。搜索 "x64 Native Tools Command Prompt"

### Q: 编译报错 "std::byte" 冲突
**A:** 项目已通过 `_HAS_STD_BYTE=0` 宏解决此问题，确保 CMakeLists.txt 中包含此定义

### Q: 想用 Visual Studio IDE 打开项目
**A:** 运行 `cmake -B build -G "Visual Studio 17 2022" -A x64`，然后用 VS 打开 `build\YcJokerCalendar.sln`
