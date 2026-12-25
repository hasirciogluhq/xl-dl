// A DLL with a state of its own, which user.c needs: whoever shares it sees the same count.
static int count;

__declspec(dllexport) int shared_next(void) { return ++count; }
