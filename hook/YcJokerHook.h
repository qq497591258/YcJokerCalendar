/**
 * YcJokerHook.h - 任务栏时钟 Hook DLL 共享头文件
 *
 * 注入到 explorer.exe，劫持时间格式化 API，
 * 替换 Windows 右下角时钟显示为自定义格式。
 *
 * 通信机制（参考YcJokerCalendar架构）：
 *   - 共享内存 "YcJokerHookConfig": YcJokerCalendar 写入模板配置
 *   - 命名管道 "\\.\pipe\YcJokerPipe": DLL → App 双向通信
 *     DLL 检测到时钟点击/日历弹窗时，通过管道发送消息给 App
 *   - 命名信号量 "YcJokerClickSemaphore": 点击事件同步
 *   - 命名事件 "YcJokerClockClicked": 兼容旧版，DLL 触发通知 App
 *   - 命名事件 "YcJokerClockRightClicked": 兼容旧版，右键点击通知
 */

#ifndef YCJOKERHOOK_H
#define YCJOKERHOOK_H

#include <windows.h>

// 共享内存名称
#define YCJOKER_SHARED_MEM_NAME  L"YcJokerHookConfig"

// 共享内存大小
#define YCJOKER_SHARED_MEM_SIZE  4096

// 命名管道 - DLL 与 App 之间的双向通信通道
#define YCJOKER_PIPE_NAME        L"\\\\.\\pipe\\YcJokerPipe"

// 命名信号量 - 点击事件同步
#define YCJOKER_CLICK_SEMAPHORE  L"YcJokerClickSemaphore"

// 命名事件 - 时钟区域被点击时 DLL 触发此事件（保留兼容）
#define YCJOKER_CLOCK_CLICK_EVENT      L"YcJokerClockClicked"
#define YCJOKER_CLOCK_RCLICK_EVENT     L"YcJokerClockRightClicked"

// 时钟区域检测：时钟在 TrayNotifyWnd 左侧的宽度（像素）
#define YCJOKER_CLOCK_AREA_WIDTH       200

// 配置标志位
#define YCJOKER_FLAG_ENABLED          0x0001  // Hook 是否启用
#define YCJOKER_FLAG_FORCE_SECOND     0x0002  // 强制每秒刷新（修改 GetLocalTime）

// ============================================================
// 管道消息类型
// ============================================================

// DLL → App 的消息类型
#define YCJOKER_MSG_LEFT_CLICK        1   // 左键点击时钟区域
#define YCJOKER_MSG_RIGHT_CLICK       2   // 右键点击时钟区域
#define YCJOKER_MSG_CALENDAR_POPUP    3   // 检测到日历弹窗出现
#define YCJOKER_MSG_CALENDAR_CLOSED   4   // 日历弹窗已关闭
#define YCJOKER_MSG_HEARTBEAT         5   // 心跳（DLL 仍在运行）

// App → DLL 的消息类型
#define YCJOKER_MSG_ACK               100 // 确认收到
#define YCJOKER_MSG_DISABLE           101 // 禁用 Hook
#define YCJOKER_MSG_ENABLE            102 // 启用 Hook
#define YCJOKER_MSG_RELOAD_CONFIG     103 // 重新加载配置

// 外部工具 → App 的消息类型（通过管道发送）
#define YCJOKER_MSG_SHOW_WINDOW       200 // 外部触发显示窗口

// 管道消息结构
#pragma pack(push, 1)
typedef struct _YCJOKER_PIPE_MSG {
    DWORD   dwMsgType;              // 消息类型 (YCJOKER_MSG_xxx)
    DWORD   dwTimestamp;            // 时间戳 (GetTickCount)
    POINT   ptClick;                // 点击坐标（仅点击消息有效）
    DWORD   dwExtra;                // 附加数据
    WCHAR   szText[128];            // 附加文本
} YCJOKER_PIPE_MSG, *PYCJOKER_PIPE_MSG;
#pragma pack(pop)

// 共享内存布局
#pragma pack(push, 1)
typedef struct _YCJOKER_HOOK_CONFIG {
    DWORD   dwVersion;              // 版本号，用于检测配置变更
    DWORD   dwFlags;                // 标志位
    WCHAR   szTimeLine[256];        // 时间行模板 (如 "%time%")
    WCHAR   szDateLine[256];        // 日期行模板 (如 "%date% %weekday%")
    WCHAR   szLunarLine[256];       // 农历行模板 (如 "%lunar_date%")
    WCHAR   szTooltipLine[512];     // 托盘提示模板
    WCHAR   szTimeFormat[64];       // 原始时间格式 (用于匹配时钟调用)
    WCHAR   szDateFormat[64];       // 原始日期格式 (用于匹配时钟调用)
    DWORD   bMenuActive;            // App 右键菜单是否正在显示（1=是，DLL 不吞鼠标）
} YCJOKER_HOOK_CONFIG, *PYCJOKER_HOOK_CONFIG;
#pragma pack(pop)

// DLL 导出函数
#ifdef YCJOKERHOOK_EXPORTS
#define YCJOKERHOOK_API __declspec(dllexport)
#else
#define YCJOKERHOOK_API __declspec(dllimport)
#endif

extern "C" YCJOKERHOOK_API DWORD WINAPI YcJokerHook_Unload(LPVOID reserved);

#endif // YCJOKERHOOK_H
