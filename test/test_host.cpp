// Standalone test host for the Floating Folders mod.
//
// Compiles the exact same mod source as a normal Windows program, so the
// folders can be tested on the real desktop without injecting anything into
// explorer.exe. Differences from the Windhawk build (all behind FF_STANDALONE):
//   * settings come from the schema defaults (override with FF_<name> env vars,
//     e.g. FF_visibilityMode=desktopLayer, FF_appearance_blurRadius=10)
//   * data goes to %LOCALAPPDATA%\FloatingFoldersTest\folders.json
//   * the UI starts immediately instead of waiting for Progman
//   * the folder context menu has an "Exit test host" item
#define FF_STANDALONE 1
#include "../floating-folders.wh.cpp"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!Wh_ModInit()) return 1;
    if (g_uiThread) WaitForSingleObject(g_uiThread, INFINITE);
    Wh_ModUninit();
    return 0;
}
