#include <windows.h>

#include "app.h"

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    // 双击运行时工作目录可能是别处，先切回 exe 所在目录
    wchar_t p[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, p, MAX_PATH);
    if (n) {
        for (int i = (int)n - 1; i >= 0; --i) {
            if (p[i] == L'\\' || p[i] == L'/') { p[i] = 0; break; }
        }
        SetCurrentDirectoryW(p);
    }
    return runApp(hi);
}
