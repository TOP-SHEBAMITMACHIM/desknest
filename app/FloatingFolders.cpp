// DeskNest — the standalone app (no Windhawk needed).
//
// Builds the same source as the Windhawk mod, as a normal Windows program that
// starts with Windows. Differences from the mod (all behind FF_STANDALONE):
//   * settings window + settings.json in %LOCALAPPDATA%\FloatingFolders
//   * tray icon, automatic updates from GitHub releases
//   * "New floating folder" in the desktop's right-click menu, which runs
//     DeskNest.exe --new-folder
#define FF_STANDALONE 1
#include "../floating-folders.wh.cpp"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR cmdLine, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (cmdLine && wcsstr(cmdLine, L"--new-folder")) {
        // From the desktop menu: hand it to the running copy if there is one.
        HWND running = FindWindowW(kControllerClass, nullptr);
        if (running) {
            DWORD pid = 0;
            GetWindowThreadProcessId(running, &pid);
            AllowSetForegroundWindow(pid);  // so its name box can take the keyboard
            POINT pt;
            GetCursorPos(&pt);
            PostMessageW(running, WM_APP_NEWFOLDER_AT, (WPARAM)(INT_PTR)pt.x, (LPARAM)(INT_PTR)pt.y);
            return 0;
        }
        g_startWithNewFolder = true;
    }
    if (!Wh_ModInit()) return 1;
    if (g_uiThread) WaitForSingleObject(g_uiThread, INFINITE);
    Wh_ModUninit();
    return 0;
}
