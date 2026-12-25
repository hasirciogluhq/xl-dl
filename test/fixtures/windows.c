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

// The order of the calls at the start, one decimal digit each: 1 the TLS callback, 2 `DllMain`.
static int started;
static HINSTANCE module;
extern IMAGE_DOS_HEADER __ImageBase;

static void NTAPI callback(PVOID self, DWORD reason, PVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) started = started * 10 + 1;
}
__attribute__((section(".CRT$XLB"), used)) static const PIMAGE_TLS_CALLBACK callbacks = callback;

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        started = started * 10 + 2;
        module = self;
        return GetEnvironmentVariableA("XL_DL_REFUSE", 0, 0) == 0;
    }
    if (reason == DLL_THREAD_ATTACH) InterlockedIncrement(&attached);
    if (reason == DLL_THREAD_DETACH) InterlockedIncrement(&detached);
    if (reason == DLL_PROCESS_DETACH && ended) *ended = 1 + (reserved != 0) + 10 * counter;
    return TRUE;
}

API int start_order(void) { return started; }
/// 1 when `DllMain` got the address this library is at.
API int own_module(void) { return module == (HINSTANCE)&__ImageBase; }
/// 1 when Windows' own question "which library is this address in" finds this library, for code and for data.
API int own_header(void) {
    PVOID code = 0, data = 0;
    RtlPcToFileHeader((PVOID)own_header, &code);
    return RtlPcToFileHeader(&target, &data) == &__ImageBase && code == &__ImageBase && data == &__ImageBase;
}
/// 1 when it also finds a library that Windows loaded, and nothing for an address in none.
API int other_header(void) {
    PVOID system = 0, none = 0;
    HMODULE kernel = GetModuleHandleA("kernel32.dll");
    RtlPcToFileHeader((PVOID)GetProcAddress(kernel, "GetTickCount"), &system);
    return system != 0 && system != (PVOID)&__ImageBase && RtlPcToFileHeader(&none, &none) == 0;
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
