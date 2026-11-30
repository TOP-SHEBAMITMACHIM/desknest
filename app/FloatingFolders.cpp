// Floating Folders — standalone app (no Windhawk needed).
//
// Builds the same source as the Windhawk mod, as a normal Windows program that
// starts with Windows. Differences from the mod (all behind FF_STANDALONE):
//   * settings live in %LOCALAPPDATA%\FloatingFolders\settings.json
//     (right-click a folder > Settings… opens it; changes apply on save)
//   * data in %LOCALAPPDATA%\FloatingFolders\folders.json (imported from the
//     Windhawk mod's data on first run)
//   * the folder menu has "Exit Floating Folders"
//   * no hook into Explorer's classic context menu (New > Floating folder
//     works in every desktop menu)
#define FF_STANDALONE 1
#include "../floating-folders.wh.cpp"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!Wh_ModInit()) return 1;
    if (g_uiThread) WaitForSingleObject(g_uiThread, INFINITE);
    Wh_ModUninit();
    return 0;
}
