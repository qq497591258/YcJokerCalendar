/**
 * YcJokerInjector.cpp - DLL 注入器
 *
 * 将 YcJokerHook.dll 注入到 explorer.exe 进程，
 * 或从 explorer.exe 卸载 YcJokerHook.dll。
 *
 * 用法：
 *   YcJokerInjector.exe install   - 注入 DLL
 *   YcJokerInjector.exe uninstall - 卸载 DLL
 *   YcJokerInjector.exe status    - 检查注入状态
 */

#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string>

// DLL 名称
static const WCHAR* HOOK_DLL_NAME = L"YcJokerHook.dll";

// 查找 explorer.exe 的 PID
static DWORD FindExplorerPID() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);

    DWORD pid = 0;
    if (Process32FirstW(hSnapshot, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"explorer.exe") == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(hSnapshot, &pe));
    }

    CloseHandle(hSnapshot);
    return pid;
}

// 检查 DLL 是否已注入到目标进程
static bool IsDllInjected(DWORD pid) {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (hSnapshot == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32W me = {};
    me.dwSize = sizeof(me);

    bool found = false;
    if (Module32FirstW(hSnapshot, &me)) {
        do {
            if (_wcsicmp(me.szModule, HOOK_DLL_NAME) == 0) {
                found = true;
                break;
            }
        } while (Module32NextW(hSnapshot, &me));
    }

    CloseHandle(hSnapshot);
    return found;
}

// 获取 DLL 完整路径
static std::wstring GetDllPath() {
    WCHAR exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    // DLL 与注入器在同一目录
    std::wstring path(exePath);
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos)
        path = path.substr(0, pos + 1);
    path += HOOK_DLL_NAME;
    return path;
}

// 注入 DLL 到目标进程
static bool InjectDll(DWORD pid) {
    std::wstring dllPath = GetDllPath();

    // 检查 DLL 文件是否存在
    if (GetFileAttributesW(dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"[ERROR] DLL not found: %s\n", dllPath.c_str());
        return false;
    }

    // 打开目标进程
    HANDLE hProcess = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
        PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
        FALSE, pid);
    if (!hProcess) {
        wprintf(L"[ERROR] OpenProcess failed (error %lu). Try running as Administrator.\n", GetLastError());
        return false;
    }

    // 在目标进程中分配内存
    SIZE_T pathSize = (dllPath.size() + 1) * sizeof(WCHAR);
    LPVOID pRemotePath = VirtualAllocEx(hProcess, nullptr, pathSize,
        MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!pRemotePath) {
        wprintf(L"[ERROR] VirtualAllocEx failed (error %lu)\n", GetLastError());
        CloseHandle(hProcess);
        return false;
    }

    // 写入 DLL 路径
    if (!WriteProcessMemory(hProcess, pRemotePath, dllPath.c_str(), pathSize, nullptr)) {
        wprintf(L"[ERROR] WriteProcessMemory failed (error %lu)\n", GetLastError());
        VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    // 获取 LoadLibraryW 地址
    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    FARPROC pLoadLibrary = GetProcAddress(hKernel32, "LoadLibraryW");
    if (!pLoadLibrary) {
        wprintf(L"[ERROR] GetProcAddress failed\n");
        VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    // 创建远程线程调用 LoadLibraryW
    HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0,
        (LPTHREAD_START_ROUTINE)pLoadLibrary, pRemotePath, 0, nullptr);
    if (!hThread) {
        wprintf(L"[ERROR] CreateRemoteThread failed (error %lu)\n", GetLastError());
        VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    // 等待线程完成
    WaitForSingleObject(hThread, 5000);

    // 获取线程退出码（LoadLibraryW 返回值）
    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);

    CloseHandle(hThread);
    VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
    CloseHandle(hProcess);

    if (exitCode == 0) {
        wprintf(L"[ERROR] LoadLibraryW returned NULL in target process\n");
        return false;
    }

    return true;
}

// 卸载 DLL
static bool UnloadDll(DWORD pid) {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        wprintf(L"[ERROR] CreateToolhelp32Snapshot failed\n");
        return false;
    }

    MODULEENTRY32W me = {};
    me.dwSize = sizeof(me);

    HMODULE hRemoteDll = nullptr;
    if (Module32FirstW(hSnapshot, &me)) {
        do {
            if (_wcsicmp(me.szModule, HOOK_DLL_NAME) == 0) {
                hRemoteDll = me.hModule;
                break;
            }
        } while (Module32NextW(hSnapshot, &me));
    }
    CloseHandle(hSnapshot);

    if (!hRemoteDll) {
        wprintf(L"[INFO] DLL is not loaded in target process\n");
        return true;
    }

    std::wstring dllPath = GetDllPath();
    HMODULE hLocalDll = LoadLibraryExW(dllPath.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!hLocalDll) {
        wprintf(L"[ERROR] Cannot inspect DLL exports (error %lu)\n", GetLastError());
        return false;
    }
    FARPROC pLocalUnload = GetProcAddress(hLocalDll, "YcJokerHook_Unload");
    if (!pLocalUnload) {
        wprintf(L"[ERROR] Safe unload export is missing\n");
        FreeLibrary(hLocalDll);
        return false;
    }
    const uintptr_t unloadOffset = reinterpret_cast<const BYTE*>(pLocalUnload) -
                                   reinterpret_cast<const BYTE*>(hLocalDll);
    FreeLibrary(hLocalDll);

    // 在 DLL 内部执行资源清理和 FreeLibraryAndExitThread，避免外部 FreeLibrary
    // 在计时器回调、子类化或 MinHook 仍运行时卸载 Explorer 中的代码。
    HANDLE hProcess = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,
        FALSE, pid);
    if (!hProcess) {
        wprintf(L"[ERROR] OpenProcess failed (error %lu)\n", GetLastError());
        return false;
    }

    LPTHREAD_START_ROUTINE pRemoteUnload = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        reinterpret_cast<BYTE*>(hRemoteDll) + unloadOffset);
    for (int attempt = 0; attempt < 8 && IsDllInjected(pid); ++attempt) {
        HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0,
            pRemoteUnload, nullptr, 0, nullptr);
        if (!hThread) {
            wprintf(L"[ERROR] CreateRemoteThread failed (error %lu)\n", GetLastError());
            CloseHandle(hProcess);
            return false;
        }

        DWORD waitResult = WaitForSingleObject(hThread, 15000);
        DWORD exitCode = 0;
        GetExitCodeThread(hThread, &exitCode);
        CloseHandle(hThread);
        if (waitResult != WAIT_OBJECT_0 || exitCode != 0) {
            wprintf(L"[ERROR] Safe DLL unload failed (wait=%lu, code=%lu)\n", waitResult, exitCode);
            CloseHandle(hProcess);
            return false;
        }
    }
    CloseHandle(hProcess);
    return !IsDllInjected(pid);
}

int wmain(int argc, wchar_t* argv[]) {
    wprintf(L"YcJokerCalendar Injector v1.0\n");
    wprintf(L"============================\n\n");

    if (argc < 2) {
        wprintf(L"Usage: YcJokerInjector.exe [install|uninstall|status]\n");
        return 1;
    }

    std::wstring cmd(argv[1]);

    DWORD pid = FindExplorerPID();
    if (pid == 0) {
        wprintf(L"[ERROR] explorer.exe not found\n");
        return 1;
    }
    wprintf(L"explorer.exe PID: %lu\n\n", pid);

    if (cmd == L"install") {
        if (IsDllInjected(pid)) {
            wprintf(L"[INFO] DLL already injected\n");
            return 0;
        }
        wprintf(L"Injecting %s into explorer.exe...\n", HOOK_DLL_NAME);
        if (InjectDll(pid)) {
            wprintf(L"[OK] DLL injected successfully\n");
        } else {
            wprintf(L"[FAILED] DLL injection failed\n");
            return 1;
        }
    }
    else if (cmd == L"uninstall") {
        if (!IsDllInjected(pid)) {
            wprintf(L"[INFO] DLL is not injected\n");
            return 0;
        }
        wprintf(L"Unloading %s from explorer.exe...\n", HOOK_DLL_NAME);
        if (UnloadDll(pid)) {
            wprintf(L"[OK] DLL unloaded successfully\n");
        } else {
            wprintf(L"[FAILED] DLL unload failed\n");
            return 1;
        }
    }
    else if (cmd == L"status") {
        if (IsDllInjected(pid)) {
            wprintf(L"[STATUS] DLL is injected into explorer.exe\n");
        } else {
            wprintf(L"[STATUS] DLL is NOT injected\n");
        }
    }
    else {
        wprintf(L"Unknown command: %s\n", cmd.c_str());
        wprintf(L"Usage: YcJokerInjector.exe [install|uninstall|status]\n");
        return 1;
    }

    return 0;
}
