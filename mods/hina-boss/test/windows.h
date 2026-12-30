/* The little of Windows the mod uses, for lobby_test. */
#pragma once
#include <stdint.h>
typedef int LONG; typedef uint32_t DWORD; typedef void* HANDLE; typedef short SHORT;
#define MAX_PATH 260
#define CP_UTF8 65001
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_LBUTTON 1
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define FILE_APPEND_DATA 4
#define FILE_SHARE_READ 1
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_NORMAL 0x80
static inline LONG InterlockedExchange(volatile LONG* p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedIncrement(volatile LONG* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
extern uint32_t GetTickCount(void);
static inline SHORT GetAsyncKeyState(int vk) { (void)vk; return 0; }
static inline int MultiByteToWideChar(unsigned a, unsigned b, const char* c, int d, wchar_t* e, int f) { return 0; }
static inline HANDLE CreateFileW(const wchar_t* a, DWORD b, DWORD c, void* d, DWORD e, DWORD f, HANDLE g) { return INVALID_HANDLE_VALUE; }
static inline int WriteFile(HANDLE a, const void* b, DWORD c, DWORD* d, void* e) { return 0; }
static inline int CloseHandle(HANDLE a) { return 0; }
typedef void* HMODULE;
typedef void* FARPROC;
static inline HMODULE GetModuleHandleA(const char* n) { (void)n; return 0; }
static inline FARPROC GetProcAddress(HMODULE m, const char* n) { (void)m; (void)n; return 0; }
