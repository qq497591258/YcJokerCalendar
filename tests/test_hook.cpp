/**
 * test_hook.cpp - 独立测试 MinHook 是否能 Hook kernelbase.dll 的 GetTimeFormatEx
 *
 * 编译: cl /EHsc /I..\3rdparty\minhook\include test_hook.cpp ..\3rdparty\minhook\lib\libMinHook.x64.lib
 */

#include <windows.h>
#include <datetimeapi.h>
#include <stdio.h>
#include "../3rdparty/minhook/include/MinHook.h"

typedef int (WINAPI *PFN_GetTimeFormatEx)(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpTime,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchTime) LPWSTR lpTimeStr,
    _In_        int      cchTime
);

static PFN_GetTimeFormatEx g_Original = nullptr;
static int g_callCount = 0;

static int WINAPI Hooked_GetTimeFormatEx(
    _In_opt_    LPCWSTR lpLocaleName,
    _In_        DWORD    dwFlags,
    _In_opt_    const SYSTEMTIME *lpTime,
    _In_opt_    LPCWSTR  lpFormat,
    _Out_writes_opt_(cchTime) LPWSTR lpTimeStr,
    _In_        int      cchTime
) {
    g_callCount++;
    wprintf(L"[HOOK] GetTimeFormatEx called! count=%d\n", g_callCount);
    return g_Original(lpLocaleName, dwFlags, lpTime, lpFormat, lpTimeStr, cchTime);
}

int main() {
    wprintf(L"=== MinHook Test for GetTimeFormatEx ===\n\n");

    // 1. 检查 kernelbase.dll 中的函数地址
    HMODULE hKB = GetModuleHandleW(L"kernelbase.dll");
    auto pFunc = (PFN_GetTimeFormatEx)GetProcAddress(hKB, "GetTimeFormatEx");
    wprintf(L"kernelbase.dll: %p\n", hKB);
    wprintf(L"GetTimeFormatEx: %p\n", pFunc);

    // 2. 读取函数前16字节
    unsigned char* pBytes = (unsigned char*)pFunc;
    wprintf(L"Before hook bytes: ");
    for (int i = 0; i < 16; i++) wprintf(L"%02X ", pBytes[i]);
    wprintf(L"\n");

    // 3. 初始化 MinHook
    MH_STATUS status = MH_Initialize();
    wprintf(L"MH_Initialize: %d (%s)\n", status, MH_StatusToString(status));

    // 4. 创建 Hook
    status = MH_CreateHook(pFunc, &Hooked_GetTimeFormatEx,
        reinterpret_cast<LPVOID*>(&g_Original));
    wprintf(L"MH_CreateHook: %d (%s)\n", status, MH_StatusToString(status));

    if (status != MH_OK) {
        wprintf(L"FAILED to create hook!\n");
        MH_Uninitialize();
        return 1;
    }

    // 5. 读取函数前16字节（Hook 创建后但未启用）
    wprintf(L"After CreateHook bytes: ");
    for (int i = 0; i < 16; i++) wprintf(L"%02X ", pBytes[i]);
    wprintf(L"\n");

    // 6. 启用 Hook
    status = MH_EnableHook(pFunc);
    wprintf(L"MH_EnableHook: %d (%s)\n", status, MH_StatusToString(status));

    if (status != MH_OK) {
        wprintf(L"FAILED to enable hook!\n");
        MH_Uninitialize();
        return 1;
    }

    // 7. 读取函数前16字节（Hook 启用后）
    wprintf(L"After EnableHook bytes: ");
    for (int i = 0; i < 16; i++) wprintf(L"%02X ", pBytes[i]);
    wprintf(L"\n");

    // 8. 调用 GetTimeFormatEx 测试
    wprintf(L"\n--- Calling GetTimeFormatEx ---\n");
    SYSTEMTIME st;
    GetLocalTime(&st);
    WCHAR buf[64] = {};
    int ret = GetTimeFormatEx(nullptr, 0, &st, nullptr, buf, 64);
    wprintf(L"GetTimeFormatEx returned: %d, buf='%s'\n", ret, buf);
    wprintf(L"Hook call count: %d\n", g_callCount);

    // 9. 再调用一次
    ret = GetTimeFormatEx(nullptr, 0, &st, nullptr, buf, 64);
    wprintf(L"Second call returned: %d, buf='%s'\n", ret, buf);
    wprintf(L"Hook call count: %d\n", g_callCount);

    // 10. 清理
    MH_DisableHook(pFunc);
    MH_Uninitialize();

    wprintf(L"\n=== Test Complete ===\n");
    if (g_callCount > 0) {
        wprintf(L"SUCCESS: Hook is working!\n");
    } else {
        wprintf(L"FAILURE: Hook was never called!\n");
    }

    return g_callCount > 0 ? 0 : 1;
}
