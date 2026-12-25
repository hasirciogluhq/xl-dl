// A process to inject into: it writes its own id to `target.pid`, then spins until `inject.marker` appears, so a test can
// find it, inject a DLL, and see that the DLL ran. It leaves after a few seconds in any case.
#include <windows.h>
#include <stdio.h>

int main(void) {
    FILE *f = fopen("target.pid", "w");
    if (f) { fprintf(f, "%lu", GetCurrentProcessId()); fclose(f); }
    for (int i = 0; i < 300; i++) {
        if (GetFileAttributesA("inject.marker") != INVALID_FILE_ATTRIBUTES) break;
        Sleep(50);
    }
    return 0;
}
