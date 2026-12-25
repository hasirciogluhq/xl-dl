// A DLL that imports from shared.dll.
__declspec(dllimport) int shared_next(void);

__declspec(dllexport) int use_shared(void) { return shared_next(); }
