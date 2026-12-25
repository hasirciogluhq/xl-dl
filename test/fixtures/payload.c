// A DLL to inject into target.c. It proves the injected DLL is driven exactly as the OS loader would drive it:
//   - DllMain is called for the process and for every thread the target starts afterwards (through the companion);
//   - a thread-local variable has its own value in every thread (the loader gives each thread its own TLS block).
// It writes small files the injector watches for, and exports a function the injector finds by address. It imports only
// from the C runtime and kernel32, so it loads into any process that has the same runtime.
#include <windows.h>

// With a C runtime (clang-cl /MT on CI) `slot` is a real thread-local, which proves per-thread TLS. Built without a runtime
// (the Wine run, which needs a kernel32-only DLL) it is an ordinary static, and the test still exercises the per-thread
// DllMain path; the thread-local value is then checked for real only on the CI runner.
#if defined(PAYLOAD_NO_TLS)
static int slot;
#else
__declspec(thread) int slot;        // its own in every thread
#endif
extern IMAGE_DOS_HEADER __ImageBase;
static volatile long threads;       // how many threads have attached

__declspec(dllexport) int injected_ran(void) { return slot; }

// Overwrites a one-byte marker file.
static void mark(const char* name) {
    HANDLE h = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD wrote;
        WriteFile(h, "1", 1, &wrote, 0);
        CloseHandle(h);
    }
}

// Appends one byte, so the file's size counts the calls.
static void tick(const char* name) {
    HANDLE h = CreateFileA(name, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, 0, 0);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD wrote;
        WriteFile(h, "x", 1, &wrote, 0);
        CloseHandle(h);
    }
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH:
            slot = 1;                       // the init thread's own value
            PVOID base = 0;                 // raising a C++ exception or an xlang panic needs this answer
            if (RtlPcToFileHeader((PVOID)mark, &base) == &__ImageBase && base == &__ImageBase) mark("pl.header");
            mark("pl.attach");
            break;
        case DLL_THREAD_ATTACH:
            slot = 2;                       // this new thread's own value
            InterlockedIncrement(&threads);
            tick("pl.threads");
            break;
        case DLL_THREAD_DETACH:
            if (slot == 2) mark("pl.tls_ok");   // still 2: this thread kept its own TLS block
            break;
        case DLL_PROCESS_DETACH:
            mark("pl.detach");
            break;
    }
    return TRUE;
}
