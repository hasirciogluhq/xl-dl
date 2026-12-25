// A DLL with what a loader must serve on Windows: thread-local variables with a relocated initial value, `DllMain` calls
// for threads, an exception table, a forwarded export. Built with clang, for MSVC on Windows and for MinGW elsewhere.
#include <windows.h>

#define API __declspec(dllexport)

static int target = 5;
static __declspec(thread) int counter = 7;
static __declspec(thread) int *pointer = &target;
static __declspec(thread) int zeros[1000];

static volatile LONG attached, detached;
static int *ended;

#pragma comment(linker, "/export:ticks=kernel32.GetTickCount")

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) return GetEnvironmentVariableA("XL_DL_REFUSE", 0, 0) == 0;
    if (reason == DLL_THREAD_ATTACH) InterlockedIncrement(&attached);
    if (reason == DLL_THREAD_DETACH) InterlockedIncrement(&detached);
    if (reason == DLL_PROCESS_DETACH && ended) *ended = 1 + (reserved != 0) + 10 * counter;
    return TRUE;
}

API int bump(void) { return ++counter; }
API int follow(void) { return *pointer; }
API int zero_sum(void) {
    int sum = 0;
    for (int i = 0; i < 1000; i++) sum += zeros[i]++;
    return sum;
}
API int attached_count(void) { return attached; }
API int detached_count(void) { return detached; }
API void tell_end(int *at) { ended = at; }

__attribute__((noinline)) static int fault(volatile int *at) { return *at; }

/// 1 when the handler ran, which needs the exception table.
API int caught(void) {
    __try {
        return fault(0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1;
    }
}
