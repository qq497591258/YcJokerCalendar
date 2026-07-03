# WinCal 构建指南

## 前置条件

你需要安装以下 3 个工具（必须手动安装，无法自动完成）：

### 1. Visual Studio Build Tools 2022（约 6GB）

1. 访问 https://visualstudio.microsoft.com/zh-hans/visual-cpp-build-tools/
2. 点击 "下载 Build Tools"
3. 运行安装程序
4. 勾选 **"使用 C++ 的桌面开发"** 工作负载
5. 点击安装，等待完成

### 2. Qt 6（约 2-4GB）

1. 访问 https://www.qt.io/download-qt-installer
2. 下载并运行 Qt 在线安装器
3. 登录/注册 Qt 账号
4. 选择安装路径（建议 `C:\Qt`）
5. 在组件选择页面：
   - 展开 `Qt 6.x.x`（选最新 LTS 版本）
   - 勾选 **`MSVC 2019/2022 64-bit`**
   - 勾选 **`Qt SQL`**（通常默认包含）
6. 点击安装，等待完成

### 3. CMake（约 50MB，VS Build Tools 可能已自带）

1. 访问 https://cmake.org/download/
2. 下载 `cmake-x.xx.x-windows-x86_64.msi`
3. 安装时**务必勾选 "Add CMake to system PATH for all users"**

---

## 快速编译

安装完成后，按以下步骤编译：

### 方法一：使用一键脚本

1. 编辑 `build.bat`，修改 `QT_PATH` 为你的实际 Qt 安装路径：
   ```
   set QT_PATH=C:\Qt\6.6.3\msvc2019_64
   ```
   > 注意：路径中的版本号要和你安装的 Qt 版本一致

2. 双击运行 `build.bat`

### 方法二：手动编译

1. 打开 **"x64 Native Tools Command Prompt for VS 2022"**
   （从开始菜单搜索，这是 VS 自带的命令行工具）

2. 进入项目目录：
   ```cmd
   cd /d E:\Desktop\WinCal
   ```

3. 配置 CMake（替换 Qt 路径）：
   ```cmd
   cmake -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.6.3\msvc2019_64 -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
   ```

4. 编译：
   ```cmd
   cmake --build build --config Release
   ```

5. 部署 Qt 依赖：
   ```cmd
   cd build
   C:\Qt\6.6.3\msvc2019_64\bin\windeployqt.exe --release WinCal.exe
   cd ..
   ```

6. 运行：
   ```cmd
   build\WinCal.exe
   ```

---

## 常见问题

### Q: cmake 报错 "Could NOT find Qt6"
**A:** 检查 `CMAKE_PREFIX_PATH` 是否指向正确的 Qt 路径。路径格式为 `C:\Qt\版本号\编译器`，例如 `C:\Qt\6.6.3\msvc2019_64`

### Q: 编译报错 "cl.exe 不是内部命令"
**A:** 需要在 VS 的 x64 命令行中编译，不要用普通 cmd。搜索 "x64 Native Tools Command Prompt"

### Q: 运行报错缺少 DLL
**A:** 需要运行 `windeployqt` 步骤来收集 Qt 依赖

### Q: 想用 Visual Studio IDE 打开项目
**A:** 运行 `cmake -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.6.3\msvc2019_64 -G "Visual Studio 17 2022" -A x64`，然后用 VS 打开 `build\WinCal.sln`
