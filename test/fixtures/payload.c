// A DLL to inject into target.c: its DllMain writes a file so the injector can tell it ran, and an export the injector can
// find by address. It imports from kernel32, so binding against the target's modules is exercised. No thread-local variables.
#include <windows.h>

static int ran;

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        ran = 1;
        HANDLE h = CreateFileA("inject.marker", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD wrote;
            WriteFile(h, "in", 2, &wrote, 0);
            CloseHandle(h);
        }
    }
    if (reason == DLL_PROCESS_DETACH && ran) {
        HANDLE h = CreateFileA("inject.left", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    return TRUE;
}

__declspec(dllexport) int injected_ran(void) { return ran; }
