// A process to inject into. It writes its id to `tg.pid`, then waits for the injector to say the DLL is in (`go.spawn`),
// starts one thread and joins it — so the injected DLL, if it is driven like a real one, gets a thread attach and detach —
// writes `tg.spawned`, and stays until told to stop (`go.stop`). It leaves on its own after a while in any case.
#include <windows.h>
#include <stdio.h>

static int there(const char *name) { return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES; }

static DWORD WINAPI worker(LPVOID arg) { (void)arg; Sleep(30); return 0; }

int main(void) {
    FILE *f = fopen("tg.pid", "w");
    if (f) { fprintf(f, "%lu", GetCurrentProcessId()); fclose(f); }

    for (int i = 0; i < 400 && !there("go.spawn"); i++) Sleep(25);

    HANDLE t = CreateThread(0, 0, worker, 0, 0, 0);
    if (t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }

    FILE *g = fopen("tg.spawned", "w");
    if (g) { fputc('1', g); fclose(g); }

    for (int i = 0; i < 400 && !there("go.stop"); i++) Sleep(25);
    return 0;
}
