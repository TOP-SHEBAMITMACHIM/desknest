// ==WindhawkMod==
// @id              floating-folders
// @name            Floating Folders
// @description     Android-launcher style floating folders on the Windows desktop
// @version         1.1.0
// @author          floating-folders
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -luuid -lgdiplus -lshell32 -lshlwapi -lshcore -lgdi32 -luser32 -lmsimg32 -ladvapi32 -lwinhttp -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Floating Folders

Adds Android-launcher style folders to the desktop. Each folder is a small
bubble that shows a preview of its contents. Double-click it to open a
floating panel with a grid of apps, files and shortcuts.

## Using it
* **Create a folder:** right-click any folder → *New floating folder*, or add
  a name under *Create folders* in the settings. On the first run one folder
  is created for you.
* **Add items:** drag files, folders, shortcuts or apps onto a folder bubble
  or into its open panel. Or use *Add files…* / *Add folder…* in the menu.
* **Open an item:** double-click it in the panel.
* **Reorder:** drag items inside the panel. Drag an item onto another
  folder bubble to move it there. Drag it onto the desktop or into an
  Explorer window to create a shortcut there.
* **Move / resize a folder:** drag the bubble. Drag the small handle at the
  bottom-right corner, or use Ctrl+mouse wheel, to resize it.
* **Resize the panel:** drag its bottom-right corner.
* **Rename:** click the title in the open panel, or *Rename* in the menu.
* Right-click a folder for: icon, size, lock position, duplicate, delete.
* Clicking outside the panel, or pressing Esc, closes it.

Folders only hold *references* (paths). Deleting a folder or removing an item
never deletes the real file.

## Desktop behaviour
Folder windows live in the desktop layer, directly above the desktop window
and below all normal windows. With the default visibility mode they're shown
only while the desktop is the active surface (after clicking the desktop,
Win+D, or minimizing everything) and hidden when another app becomes active.
The original desktop icons and the taskbar are not touched.

## Data
Folders and layout are saved to `folders.json` in the mod's storage folder
(`C:\ProgramData\Windhawk\ModsWritable\mod-storage\floating-folders` on a
default install). It survives Explorer and Windows restarts.

## Known limitations
* The panel blur is computed from a snapshot of the screen taken when the
  panel opens, so a video wallpaper behind it isn't live-blurred.
* Folder bubbles use a translucent tint, not a blur.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- enabled: true
  $name: Show floating folders
  $description: Turn off to hide all folders without unloading the mod
- visibilityMode: desktopLayer
  $name: When to show folders
  $options:
  - desktopLayer: Anchored to the desktop, like desktop icons
  - desktopFocused: Only while the desktop is the active window
- theme: auto
  $name: Theme
  $options:
  - auto: Automatic (follow Windows dark/light mode)
  - dark: Dark
  - light: Light
  - glass: Colorful glass
  - custom: Custom colors (below)
- hotkey: Ctrl+Alt+F
  $name: Hotkey that brings all folders above windows
  $description: e.g. Ctrl+Alt+F, Ctrl+Alt+D; empty to disable
- language: auto
  $name: Language
  $options:
  - auto: Automatic
  - en: English
  - he: עברית (Hebrew)
- appearance:
  - bubbleShape: rounded
    $name: Folder shape
    $options:
    - rounded: Rounded square
    - circle: Circle
    - none: No background
  - opacity: 55
    $name: Background opacity (%)
  - blurRadius: 24
    $name: Panel blur radius (px, 0 = no blur)
  - backgroundColor: "#202428"
    $name: Background color
    $description: Hex color, e.g. #202428
  - textColor: "#FFFFFF"
    $name: Text color
  - iconSize: 48
    $name: Icon size in the panel (px)
  - iconSpacing: 14
    $name: Spacing between icons (px)
  - cornerRadius: 22
    $name: Corner radius (px)
  - tileSize: 64
    $name: Default folder size (px)
  - shadow: true
    $name: Shadows
  - animations: true
    $name: Animations
  - animationDuration: 180
    $name: Animation duration (ms)
  - showLabels: true
    $name: Show folder names under the bubbles
  $name: Appearance
- behavior:
  - openFolderWith: doubleClick
    $name: Open a folder with
    $options:
    - doubleClick: Double click
    - singleClick: Single click
  - launchItemWith: doubleClick
    $name: Launch an item with
    $options:
    - doubleClick: Double click
    - singleClick: Single click
  - closeAfterLaunch: true
    $name: Close the panel after launching an item
  $name: Behavior
- newFolders: [""]
  $name: Create folders
  $description: >-
    A folder is created for every name in this list that doesn't exist yet.
    Manage existing folders by right-clicking them on the desktop.
- resetAll: false
  $name: Reset everything
  $description: >-
    Turning this on deletes all folders and their layout once and creates a
    single empty folder. Turn it off again afterwards.
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <shellscalingapi.h>
#include <objidl.h>
#include <ole2.h>
#include <gdiplus.h>
#include <commctrl.h>
#ifdef FF_STANDALONE
#include <winhttp.h>
#include <dwmapi.h>
#include <bcrypt.h>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <memory>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------

#ifdef FF_STANDALONE
static void FFLogImpl(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, args);
    va_end(args);
    OutputDebugStringW(buf);
    OutputDebugStringW(L"\n");
    wchar_t path[MAX_PATH];
    if (GetEnvironmentVariableW(L"FF_LOG_FILE", path, MAX_PATH)) {
        FILE* fp = nullptr;
        if (_wfopen_s(&fp, path, L"a, ccs=UTF-8") == 0 && fp) {
            fwprintf(fp, L"%ls\n", buf);
            fclose(fp);
        }
    }
}
#define FFLOG(fmt, ...) FFLogImpl(fmt, ##__VA_ARGS__)
#else
#define FFLOG(fmt, ...) Wh_Log(fmt, ##__VA_ARGS__)
#endif

// ---------------------------------------------------------------------------
// GUIDs (defined locally so we don't depend on which ones libuuid exports)
// ---------------------------------------------------------------------------

static const IID kIID_IUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IDropTarget = {0x00000122, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IDropSource = {0x00000121, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IDataObject = {0x0000010e, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IShellItem = {0x43826d1e, 0xe718, 0x42ee, {0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe}};
static const IID kIID_IShellItemImageFactory = {0xbcc18b79, 0xba16, 0x442f, {0x80, 0xc4, 0x8a, 0x59, 0xc3, 0x0c, 0x46, 0x3b}};
static const IID kIID_IShellItemArray = {0xb63ea76d, 0x1f85, 0x456f, {0xa1, 0x9c, 0x48, 0x15, 0x9e, 0xfa, 0x85, 0x8b}};
static const IID kIID_IFileOpenDialog = {0xd57c7288, 0xd4ad, 0x4768, {0xbe, 0x02, 0x9d, 0x96, 0x95, 0x32, 0xd9, 0x60}};
static const CLSID kCLSID_FileOpenDialog = {0xDC1C5A9C, 0xE88A, 0x4dde, {0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7}};
static const IID kIID_IDropTargetHelper = {0x4657278B, 0x411B, 0x11D2, {0x83, 0x9A, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0}};
static const IID kIID_IDragSourceHelper = {0xDE5BF786, 0x477A, 0x11D2, {0x83, 0x9D, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0}};
static const CLSID kCLSID_DragDropHelper = {0x4657278A, 0x411B, 0x11D2, {0x83, 0x9A, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0}};
static const CLSID kCLSID_FileOperation = {0x3AD05575, 0x8857, 0x4850, {0x92, 0x77, 0x11, 0xB8, 0x5B, 0xDB, 0x8E, 0x09}};
static const IID kIID_IFileOperation = {0x947AAB5F, 0x0A5C, 0x4C13, {0xB4, 0xD6, 0x4B, 0xF7, 0x83, 0x6F, 0xC9, 0xF8}};
static const CLSID kCLSID_ShellLink = {0x00021401, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IShellLinkW = {0x000214F9, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID kIID_IPersistFile = {0x0000010B, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
#ifndef FOFX_ADDUNDORECORD
#define FOFX_ADDUNDORECORD 0x20000000
#endif
static const GUID kBHID_DataObject = {0xB8C0BD9F, 0xED24, 0x455c, {0x83, 0xE6, 0xD5, 0x39, 0x0C, 0x4F, 0xE8, 0xC4}};

template <typename T>
static void SafeRelease(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

// ---------------------------------------------------------------------------
// Strings (English / Hebrew)
// ---------------------------------------------------------------------------

enum StrId {
    S_Open, S_Rename, S_ChangeIcon, S_ChooseImage, S_ResetIcon, S_Size,
    S_Small, S_Medium, S_Large, S_XLarge, S_Lock, S_AddFiles, S_AddFolder,
    S_Duplicate, S_Delete, S_NewFolder, S_RunAdmin, S_OpenLocation, S_Remove,
    S_Properties, S_SortByName, S_Close, S_EmptyHint, S_DeleteConfirm,
    S_Missing, S_DefaultName, S_NewFolderName, S_CopySuffix, S_Images,
    S_ExitTestHost, S_MoveToDesktop, S_DeleteItem, S_FolderTypeName, S_Settings, S_ShowFolders, S_CheckUpdates, S_UpdatingTo, S_UpToDate, S_Updated, S_UpdateFailed, S_Count
};

static const wchar_t* const kStringsEn[S_Count] = {
    L"Open", L"Rename", L"Change icon\u2026", L"Choose image\u2026", L"Default icon",
    L"Size", L"Small", L"Medium", L"Large", L"Extra large", L"Lock position",
    L"Add files\u2026", L"Add folder\u2026", L"Duplicate", L"Delete folder\u2026",
    L"New floating folder", L"Run as administrator", L"Open file location",
    L"Remove from folder", L"Properties", L"Sort by name", L"Close",
    L"Drag apps, files or shortcuts here",
    L"Delete the folder \"%ls\"?\n\nThe files inside it are moved back to the desktop.",
    L"\"%ls\" can't be found.\n\nRemove it from the folder?",
    L"Folder", L"New folder", L" - Copy", L"Images and icons", L"Exit DeskNest",
    L"Move to desktop", L"Delete", L"Floating folder", L"Settings…", L"Show folders",
    L"Check for updates", L"Updating to version %ls…", L"You have the latest version (%ls).", L"Updated to version %ls",
    L"Couldn't check for updates.",
};

static const wchar_t* const kStringsHe[S_Count] = {
    L"\u05E4\u05EA\u05D7",                                                 // פתח
    L"\u05E9\u05E0\u05D4 \u05E9\u05DD",                                    // שנה שם
    L"\u05E9\u05E0\u05D4 \u05E1\u05DE\u05DC\u2026",                       // שנה סמל…
    L"\u05D1\u05D7\u05E8 \u05EA\u05DE\u05D5\u05E0\u05D4\u2026",           // בחר תמונה…
    L"\u05E1\u05DE\u05DC \u05D1\u05E8\u05D9\u05E8\u05EA \u05DE\u05D7\u05D3\u05DC",  // סמל ברירת מחדל
    L"\u05D2\u05D5\u05D3\u05DC",                                           // גודל
    L"\u05E7\u05D8\u05DF",                                                 // קטן
    L"\u05D1\u05D9\u05E0\u05D5\u05E0\u05D9",                               // בינוני
    L"\u05D2\u05D3\u05D5\u05DC",                                           // גדול
    L"\u05D2\u05D3\u05D5\u05DC \u05DE\u05D0\u05D5\u05D3",                  // גדול מאוד
    L"\u05E0\u05E2\u05DC \u05DE\u05D9\u05E7\u05D5\u05DD",                  // נעל מיקום
    L"\u05D4\u05D5\u05E1\u05E3 \u05E7\u05D1\u05E6\u05D9\u05DD\u2026",     // הוסף קבצים…
    L"\u05D4\u05D5\u05E1\u05E3 \u05EA\u05D9\u05E7\u05D9\u05D9\u05D4\u2026",  // הוסף תיקייה…
    L"\u05E9\u05DB\u05E4\u05DC",                                           // שכפל
    L"\u05DE\u05D7\u05E7 \u05EA\u05D9\u05E7\u05D9\u05D9\u05D4\u2026",     // מחק תיקייה…
    L"\u05EA\u05D9\u05E7\u05D9\u05D9\u05D4 \u05DE\u05E8\u05D7\u05E4\u05EA \u05D7\u05D3\u05E9\u05D4",  // תיקייה מרחפת חדשה
    L"\u05D4\u05E4\u05E2\u05DC \u05DB\u05DE\u05E0\u05D4\u05DC",            // הפעל כמנהל
    L"\u05E4\u05EA\u05D7 \u05DE\u05D9\u05E7\u05D5\u05DD \u05E7\u05D5\u05D1\u05E5",  // פתח מיקום קובץ
    L"\u05D4\u05E1\u05E8 \u05DE\u05D4\u05EA\u05D9\u05E7\u05D9\u05D9\u05D4",  // הסר מהתיקייה
    L"\u05DE\u05D0\u05E4\u05D9\u05D9\u05E0\u05D9\u05DD",                   // מאפיינים
    L"\u05DE\u05D9\u05D9\u05DF \u05DC\u05E4\u05D9 \u05E9\u05DD",           // מיין לפי שם
    L"\u05E1\u05D2\u05D5\u05E8",                                           // סגור
    L"\u05D2\u05E8\u05D5\u05E8 \u05DC\u05DB\u05D0\u05DF \u05EA\u05D5\u05DB\u05E0\u05D5\u05EA, \u05E7\u05D1\u05E6\u05D9\u05DD \u05D0\u05D5 \u05E7\u05D9\u05E6\u05D5\u05E8\u05D9 \u05D3\u05E8\u05DA",  // גרור לכאן תוכנות, קבצים או קיצורי דרך
    L"למחוק את התיקייה \"%ls\"?\n\nהקבצים שבתוכה יוחזרו לשולחן העבודה.",
    L"\"%ls\" \u05DC\u05D0 \u05E0\u05DE\u05E6\u05D0.\n\n\u05DC\u05D4\u05E1\u05D9\u05E8 \u05D0\u05D5\u05EA\u05D5 \u05DE\u05D4\u05EA\u05D9\u05E7\u05D9\u05D9\u05D4?",
    L"\u05EA\u05D9\u05E7\u05D9\u05D9\u05D4",                              // תיקייה
    L"\u05EA\u05D9\u05E7\u05D9\u05D9\u05D4 \u05D7\u05D3\u05E9\u05D4",      // תיקייה חדשה
    L" - \u05E2\u05D5\u05EA\u05E7",                                        //  - עותק
    L"\u05EA\u05DE\u05D5\u05E0\u05D5\u05EA \u05D5\u05E1\u05DE\u05DC\u05D9\u05DD",  // תמונות וסמלים
    L"יציאה מ-DeskNest",
    L"העבר לשולחן העבודה",
    L"מחק",
    L"תיקייה מרחפת",
    L"הגדרות\u2026",
    L"הצג תיקיות",
    L"בדוק עדכונים",
    L"מעדכן לגרסה %ls\u2026",
    L"יש לך את הגרסה העדכנית (%ls).",
    L"עודכן לגרסה %ls",
    L"לא ניתן היה לבדוק עדכונים.",
};

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

enum class VisibilityMode { DesktopFocused, DesktopLayer };

struct Settings {
    bool enabled = true;
    VisibilityMode visibility = VisibilityMode::DesktopLayer;
    bool hebrew = false;
    int opacity = 55;
    int blurRadius = 24;
    COLORREF bgColor = RGB(0x20, 0x24, 0x28);
    COLORREF textColor = RGB(0xFF, 0xFF, 0xFF);
    int iconSize = 48;
    int iconSpacing = 14;
    int cornerRadius = 22;
    int tileSize = 64;
    bool shadow = true;
    bool animations = true;
    int animationMs = 180;
    bool showLabels = true;
    bool openFolderSingleClick = false;
    bool launchItemSingleClick = false;
    bool closeAfterLaunch = true;
    std::vector<std::wstring> newFolders;
    bool resetAll = false;
    bool autoUpdate = true;
    std::wstring theme = L"auto";          // auto, dark, light, glass, custom
    std::wstring bubbleShape = L"rounded"; // rounded, circle, none
    std::wstring hotkey = L"Ctrl+Alt+F";
    bool glass = false;                    // colourful bubbles + light glass panel
    bool lightTheme = false;
};

// Colours for folders without a colour of their own in the glass theme, and
// the colour choices in the folder menu.
static const COLORREF kPalette[] = {RGB(0xE5, 0x48, 0x4D), RGB(0xF7, 0x6B, 0x15), RGB(0xFF, 0xC5, 0x3D), RGB(0x30, 0xA4, 0x6C), RGB(0x12, 0xA5, 0x94),
                                    RGB(0x00, 0x90, 0xFF), RGB(0x8E, 0x4E, 0xC6), RGB(0xD6, 0x40, 0x9F), RGB(0x8B, 0x8D, 0x98)};

static bool WindowsUsesLightTheme() {
    DWORD v = 0, size = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v,
                     &size) != ERROR_SUCCESS)
        return false;
    return v != 0;
}

static Settings g_settings;

static const wchar_t* Str(StrId id) {
    return g_settings.hebrew ? kStringsHe[id] : kStringsEn[id];
}

static bool ParseColor(const std::wstring& s, COLORREF* out) {
    std::wstring t;
    for (wchar_t c : s) {
        if (c != L'#' && c != L' ') t += c;
    }
    if (t.size() != 6) return false;
    wchar_t* end = nullptr;
    unsigned long v = wcstoul(t.c_str(), &end, 16);
    if (!end || *end) return false;
    *out = RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
    return true;
}

static int Clamp(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

#ifdef FF_STANDALONE
// The standalone app keeps its settings in settings.json next to its data
// (same keys as the Windhawk settings, e.g. "appearance.opacity").
static int StandaloneSettingInt(const wchar_t* name, int def);
static std::wstring StandaloneSettingStr(const wchar_t* name, const wchar_t* def);
static int SettingInt(const wchar_t* name, int def) {
    return StandaloneSettingInt(name, def);
}
static std::wstring SettingStr(const wchar_t* name, const wchar_t* def) {
    return StandaloneSettingStr(name, def);
}
static std::wstring SettingStrIndexed(const wchar_t* fmt, int index, const wchar_t* def) {
    wchar_t key[128];
    swprintf(key, _countof(key), fmt, index);
    return StandaloneSettingStr(key, def);
}
#else
static int SettingInt(const wchar_t* name, int) {
    return Wh_GetIntSetting(name);
}
static std::wstring SettingStr(const wchar_t* name, const wchar_t*) {
    PCWSTR v = Wh_GetStringSetting(name);
    std::wstring r = v ? v : L"";
    Wh_FreeStringSetting(v);
    return r;
}
static std::wstring SettingStrIndexed(const wchar_t* fmt, int index, const wchar_t*) {
    PCWSTR v = Wh_GetStringSetting(fmt, index);
    std::wstring r = v ? v : L"";
    Wh_FreeStringSetting(v);
    return r;
}
#endif

static void LoadSettings() {
    Settings s;
    s.enabled = SettingInt(L"enabled", 1) != 0;
    s.visibility = SettingStr(L"visibilityMode", L"desktopLayer") == L"desktopFocused"
                       ? VisibilityMode::DesktopFocused
                       : VisibilityMode::DesktopLayer;
    std::wstring lang = SettingStr(L"language", L"auto");
    if (lang == L"he")
        s.hebrew = true;
    else if (lang == L"en")
        s.hebrew = false;
    else
        s.hebrew = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_HEBREW;
    s.opacity = Clamp(SettingInt(L"appearance.opacity", 55), 0, 100);
    s.blurRadius = Clamp(SettingInt(L"appearance.blurRadius", 24), 0, 80);
    ParseColor(SettingStr(L"appearance.backgroundColor", L"#202428"), &s.bgColor);
    ParseColor(SettingStr(L"appearance.textColor", L"#FFFFFF"), &s.textColor);
    s.iconSize = Clamp(SettingInt(L"appearance.iconSize", 48), 16, 128);
    s.iconSpacing = Clamp(SettingInt(L"appearance.iconSpacing", 14), 0, 64);
    s.cornerRadius = Clamp(SettingInt(L"appearance.cornerRadius", 22), 0, 64);
    s.tileSize = Clamp(SettingInt(L"appearance.tileSize", 64), 32, 256);
    s.shadow = SettingInt(L"appearance.shadow", 1) != 0;
    s.animations = SettingInt(L"appearance.animations", 1) != 0;
    s.animationMs = Clamp(SettingInt(L"appearance.animationDuration", 180), 0, 1000);
    s.showLabels = SettingInt(L"appearance.showLabels", 1) != 0;
    s.openFolderSingleClick = SettingStr(L"behavior.openFolderWith", L"doubleClick") == L"singleClick";
    s.launchItemSingleClick = SettingStr(L"behavior.launchItemWith", L"doubleClick") == L"singleClick";
    s.closeAfterLaunch = SettingInt(L"behavior.closeAfterLaunch", 1) != 0;
    for (int i = 0; i < 256; i++) {
        std::wstring name = SettingStrIndexed(L"newFolders[%d]", i, L"");
        if (name.empty()) {
            // An empty entry ends the list unless more entries follow; Windhawk
            // returns "" for indices past the end, so stop after a few blanks.
            bool more = false;
            for (int j = i + 1; j < i + 4; j++) {
                if (!SettingStrIndexed(L"newFolders[%d]", j, L"").empty()) {
                    more = true;
                    break;
                }
            }
            if (!more) break;
            continue;
        }
        s.newFolders.push_back(name);
    }
    s.resetAll = SettingInt(L"resetAll", 0) != 0;
    s.autoUpdate = SettingInt(L"autoUpdate", 1) != 0;
    auto orDefault = [](std::wstring v, const wchar_t* def) { return v.empty() ? std::wstring(def) : v; };
    s.theme = orDefault(SettingStr(L"theme", L"auto"), L"auto");
    s.bubbleShape = orDefault(SettingStr(L"appearance.bubbleShape", L"rounded"), L"rounded");
    s.hotkey = SettingStr(L"hotkey", L"Ctrl+Alt+F");
    // 1.0.0's default, which Windows 11 keeps for itself.
    if (s.hotkey == L"Win+Alt+F") s.hotkey = L"Ctrl+Alt+F";
    // Themes replace the colours; "custom" keeps the ones above.
    std::wstring theme = s.theme == L"auto" ? (WindowsUsesLightTheme() ? L"light" : L"dark") : s.theme;
    if (theme == L"dark") {
        s.bgColor = RGB(0x20, 0x24, 0x28);
        s.textColor = RGB(0xFF, 0xFF, 0xFF);
        s.opacity = 55;
    } else if (theme == L"light") {
        s.bgColor = RGB(0xF3, 0xF4, 0xF7);
        s.textColor = RGB(0x1B, 0x1B, 0x1F);
        s.opacity = 72;
        s.lightTheme = true;
    } else if (theme == L"clear") {
        s.bgColor = RGB(0xFF, 0xFF, 0xFF);
        s.textColor = RGB(0xFF, 0xFF, 0xFF);
        s.opacity = 20;
        s.blurRadius = std::max(s.blurRadius, 32);
    } else if (theme == L"glass") {
        s.bgColor = RGB(0xFF, 0xFF, 0xFF);
        s.textColor = RGB(0xFF, 0xFF, 0xFF);
        s.opacity = 16;
        s.blurRadius = std::max(s.blurRadius, 32);
        s.glass = true;
    }
    g_settings = s;
}

// ---------------------------------------------------------------------------
// Minimal JSON
// ---------------------------------------------------------------------------

struct JVal {
    enum Type { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false;
    double n = 0;
    std::wstring s;
    std::vector<JVal> a;
    std::vector<std::pair<std::wstring, JVal>> o;

    const JVal* Get(const wchar_t* key) const {
        if (t != Obj) return nullptr;
        for (auto& kv : o)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    double NumOr(const wchar_t* key, double def) const {
        const JVal* v = Get(key);
        return (v && v->t == Num) ? v->n : def;
    }
    int IntOr(const wchar_t* key, int def) const {
        return (int)std::lround(NumOr(key, def));
    }
    bool BoolOr(const wchar_t* key, bool def) const {
        const JVal* v = Get(key);
        return (v && v->t == Bool) ? v->b : def;
    }
    std::wstring StrOr(const wchar_t* key, const wchar_t* def) const {
        const JVal* v = Get(key);
        return (v && v->t == Str) ? v->s : std::wstring(def);
    }
};

class JParser {
   public:
    explicit JParser(const std::wstring& text) : s_(text) {}
    bool Parse(JVal* out) {
        if (!Value(out, 0)) return false;
        Ws();
        return p_ == s_.size();
    }

   private:
    const std::wstring& s_;
    size_t p_ = 0;

    void Ws() {
        while (p_ < s_.size() && (s_[p_] == L' ' || s_[p_] == L'\t' || s_[p_] == L'\n' || s_[p_] == L'\r' || s_[p_] == 0xFEFF)) p_++;
    }
    bool Lit(const wchar_t* lit) {
        size_t n = wcslen(lit);
        if (s_.compare(p_, n, lit) != 0) return false;
        p_ += n;
        return true;
    }
    static int Hex(wchar_t c) {
        if (c >= L'0' && c <= L'9') return c - L'0';
        if (c >= L'a' && c <= L'f') return c - L'a' + 10;
        if (c >= L'A' && c <= L'F') return c - L'A' + 10;
        return -1;
    }
    bool String(std::wstring* out) {
        if (p_ >= s_.size() || s_[p_] != L'"') return false;
        p_++;
        out->clear();
        while (p_ < s_.size()) {
            wchar_t c = s_[p_++];
            if (c == L'"') return true;
            if (c != L'\\') {
                *out += c;
                continue;
            }
            if (p_ >= s_.size()) return false;
            wchar_t e = s_[p_++];
            switch (e) {
                case L'"': *out += L'"'; break;
                case L'\\': *out += L'\\'; break;
                case L'/': *out += L'/'; break;
                case L'b': *out += L'\b'; break;
                case L'f': *out += L'\f'; break;
                case L'n': *out += L'\n'; break;
                case L'r': *out += L'\r'; break;
                case L't': *out += L'\t'; break;
                case L'u': {
                    if (p_ + 4 > s_.size()) return false;
                    int v = 0;
                    for (int i = 0; i < 4; i++) {
                        int h = Hex(s_[p_ + i]);
                        if (h < 0) return false;
                        v = v * 16 + h;
                    }
                    p_ += 4;
                    *out += (wchar_t)v;  // UTF-16 surrogates pass through as-is
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    }
    bool Value(JVal* v, int depth) {
        if (depth > 64) return false;
        Ws();
        if (p_ >= s_.size()) return false;
        wchar_t c = s_[p_];
        if (c == L'{') {
            p_++;
            v->t = JVal::Obj;
            Ws();
            if (p_ < s_.size() && s_[p_] == L'}') {
                p_++;
                return true;
            }
            for (;;) {
                Ws();
                std::wstring key;
                if (!String(&key)) return false;
                Ws();
                if (p_ >= s_.size() || s_[p_] != L':') return false;
                p_++;
                JVal child;
                if (!Value(&child, depth + 1)) return false;
                v->o.emplace_back(std::move(key), std::move(child));
                Ws();
                if (p_ < s_.size() && s_[p_] == L',') {
                    p_++;
                    continue;
                }
                if (p_ < s_.size() && s_[p_] == L'}') {
                    p_++;
                    return true;
                }
                return false;
            }
        }
        if (c == L'[') {
            p_++;
            v->t = JVal::Arr;
            Ws();
            if (p_ < s_.size() && s_[p_] == L']') {
                p_++;
                return true;
            }
            for (;;) {
                JVal child;
                if (!Value(&child, depth + 1)) return false;
                v->a.push_back(std::move(child));
                Ws();
                if (p_ < s_.size() && s_[p_] == L',') {
                    p_++;
                    continue;
                }
                if (p_ < s_.size() && s_[p_] == L']') {
                    p_++;
                    return true;
                }
                return false;
            }
        }
        if (c == L'"') {
            v->t = JVal::Str;
            return String(&v->s);
        }
        if (Lit(L"true")) {
            v->t = JVal::Bool;
            v->b = true;
            return true;
        }
        if (Lit(L"false")) {
            v->t = JVal::Bool;
            v->b = false;
            return true;
        }
        if (Lit(L"null")) {
            v->t = JVal::Null;
            return true;
        }
        size_t start = p_;
        while (p_ < s_.size() && wcschr(L"+-0123456789.eE", s_[p_])) p_++;
        if (p_ == start) return false;
        std::wstring num = s_.substr(start, p_ - start);
        wchar_t* end = nullptr;
        v->t = JVal::Num;
        v->n = wcstod(num.c_str(), &end);
        return end && *end == 0;
    }
};

static void JEscape(std::wstring& out, const std::wstring& s) {
    out += L'"';
    for (wchar_t c : s) {
        switch (c) {
            case L'"': out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20) {
                    wchar_t buf[8];
                    swprintf(buf, 8, L"\\u%04x", (unsigned)c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    out += L'"';
}

static std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string r(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), r.data(), n, nullptr, nullptr);
    return r;
}

static std::wstring FromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring r(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n);
    return r;
}

// ---------------------------------------------------------------------------
// Data model
// ---------------------------------------------------------------------------

struct Item {
    std::wstring path;  // desktop-absolute parsing name (file path, ::{CLSID}, shell:AppsFolder\...)
    std::wstring name;  // cached display name
};

class DropTarget;

struct Surface {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    uint32_t* bits = nullptr;
    int w = 0, h = 0;

    bool Ensure(int width, int height) {
        if (dc && w == width && h == height) return true;
        Destroy();
        if (width <= 0 || height <= 0) return false;
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = width;
        bi.bmiHeader.biHeight = -height;  // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        HDC screen = GetDC(nullptr);
        dc = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        void* p = nullptr;
        bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
        if (!bmp) {
            DeleteDC(dc);
            dc = nullptr;
            return false;
        }
        old = SelectObject(dc, bmp);
        bits = (uint32_t*)p;
        w = width;
        h = height;
        return true;
    }
    void Destroy() {
        if (dc) {
            SelectObject(dc, old);
            DeleteDC(dc);
            dc = nullptr;
        }
        if (bmp) {
            DeleteObject(bmp);
            bmp = nullptr;
        }
        bits = nullptr;
        w = h = 0;
    }
};

enum class MouseMode { None, Pending, Move, Resize };

struct FFolder {
    int id = 0;
    std::wstring name;
    int x = 0, y = 0;  // intended window position, physical virtual-screen pixels
    int tileSize = 64;  // DIP
    int panelW = 380, panelH = 340;  // DIP
    std::wstring icon;  // custom icon: .ico/.exe/.dll (with iconIndex) or an image file
    int iconIndex = 0;
    bool locked = false;
    std::vector<Item> items;
    std::wstring linkedPath;  // shows this disk folder instead of its own storage
    std::wstring shape;       // "" = from settings, or rounded / circle / none
    bool hasColor = false;
    COLORREF color = 0;
    bool panelAuto = true;  // panel height follows the content until resized

    // Runtime state.
    HWND hwnd = nullptr;
    DropTarget* drop = nullptr;
    Surface surf;
    int dpi = 96;
    RECT rc = {};       // window rect (screen)
    RECT bubble = {};   // bubble rect (client)
    RECT label = {};    // label rect (client)
    bool hover = false;
    bool hoverGrip = false;
    bool dragOver = false;
    int alpha = 0;
    int alphaTarget = 0;
    bool shown = false;
    MouseMode mouse = MouseMode::None;
    POINT downPt = {};
    POINT grabOffset = {};
    bool downOnGrip = false;
    bool suppressOpen = false;
    POINT dragStart = {};
    int mergeTarget = 0;
};

static std::vector<std::unique_ptr<FFolder>> g_folders;
static int g_nextId = 1;
static bool g_resetLatch = false;
static std::wstring g_dataPath;

static FFolder* FindFolder(int id) {
    for (auto& f : g_folders)
        if (f->id == id) return f.get();
    return nullptr;
}

static FFolder* FolderFromHwnd(HWND h) {
    for (auto& f : g_folders)
        if (f->hwnd == h) return f.get();
    return nullptr;
}

// ---------------------------------------------------------------------------
// Globals for the UI thread
// ---------------------------------------------------------------------------

static HMODULE g_module;
static HANDLE g_uiThread;
static DWORD g_uiThreadId;
static HANDLE g_uiReady;
static std::atomic<bool> g_uiStarted{false};
static HWND g_controller;
static HWINEVENTHOOK g_fgHook;
static HWINEVENTHOOK g_minHook;
static bool g_desktopActive = true;
static bool g_quitting = false;
static int g_modalDepth = 0;
static int g_allowZ = 0;
static bool g_overlay = false;  // all folders shown above windows (hotkey)
static HWND g_backdrop;
static ULONG_PTR g_gdipToken;
static IDropTargetHelper* g_dropHelper;
static HANDLE g_instanceMutex;

static const wchar_t kTileClass[] = L"FloatingFolders.Tile";
static const wchar_t kPanelClass[] = L"FloatingFolders.Panel";
static const wchar_t kControllerClass[] = L"FloatingFolders.Controller";
static const wchar_t kBackdropClass[] = L"FloatingFolders.Backdrop";

enum : UINT {
    WM_APP_QUIT = WM_APP + 1,
    WM_APP_SETTINGS,
    WM_APP_CHECKFG,
    WM_APP_RENAME_DONE,
    WM_APP_FILEOP,
    WM_APP_NEWFOLDER_AT,
    WM_APP_SHELLNOTIFY,
    WM_APP_TRAY,
    WM_APP_UPDATE_RESULT,
    WM_APP_MERGE,
    WM_APP_UNMINIMIZE,
    WM_APP_EXIT_OVERLAY,
};

enum : UINT_PTR {
    TIMER_SAVE = 1,
    TIMER_REZ,
    TIMER_DISPLAY,
    TIMER_QUIT_RETRY,
    TIMER_TILE_FADE,
    TIMER_PANEL_ANIM,
    TIMER_UPDATE,
};

struct ModalScope {
    ModalScope() { g_modalDepth++; }
    ~ModalScope() { g_modalDepth--; }
};

static void MarkDirty() {
    if (g_controller) SetTimer(g_controller, TIMER_SAVE, 400, nullptr);
}

// ---------------------------------------------------------------------------
// Helpers: DPI, monitors, text direction
// ---------------------------------------------------------------------------

static int Sc(int dip, int dpi) {
    return MulDiv(dip, dpi, 96);
}

static float Scf(float dip, int dpi) {
    return dip * dpi / 96.0f;
}

static int MonitorDpi(HMONITOR mon) {
    UINT dx = 96, dy = 96;
    if (FAILED(GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy))) return 96;
    return (int)dx;
}

static bool IsRtlText(const std::wstring& s) {
    for (wchar_t c : s) {
        if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF)) return true;
        if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= 0x00C0 && c < 0x0590)) return false;
    }
    return false;
}

static bool PathExistsOrVirtual(const std::wstring& path) {
    // Virtual items (::{CLSID}, shell:AppsFolder\...) can't be checked cheaply;
    // only check real file system paths.
    if (path.size() >= 3 && path[1] == L':' && path[2] == L'\\') return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (path.size() >= 2 && path[0] == L'\\' && path[1] == L'\\') return true;  // network: don't block
    return true;
}

// ---------------------------------------------------------------------------
// Desktop detection and z-order
// ---------------------------------------------------------------------------

static bool IsOurWindow(HWND h) {
    return h && GetWindowThreadProcessId(h, nullptr) == g_uiThreadId;
}

static bool ClassIs(HWND h, const wchar_t* cls) {
    wchar_t buf[128];
    if (!GetClassNameW(h, buf, _countof(buf))) return false;
    return wcscmp(buf, cls) == 0;
}

static HWND FindDesktopHost() {
    // The top-level window that hosts SHELLDLL_DefView (the desktop icons).
    // It's Progman on a fresh session / Windows 11 24H2+, and a WorkerW on
    // older builds once the wallpaper WorkerW has been spawned.
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman && FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr)) return progman;
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"WorkerW", nullptr)) != nullptr) {
        if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr)) return w;
    }
    return progman;
}

static bool IsDesktopRoot(HWND root) {
    return ClassIs(root, L"Progman") || ClassIs(root, L"WorkerW");
}

static bool IsTransientShellSurface(HWND root) {
    static const wchar_t* const kClasses[] = {
        L"Shell_TrayWnd",
        L"Shell_SecondaryTrayWnd",
        L"NotifyIconOverflowWindow",
        L"TopLevelWindowForOverflowXamlIsland",
        L"Windows.UI.Core.CoreWindow",
        L"XamlExplorerHostIslandWindow",
        L"MultitaskingViewFrame",
        L"TaskSwitcherWnd",
        L"ForegroundStaging",
        L"TaskListThumbnailWnd",
        L"#32768",
        L"Shell_InputSwitchTopLevelWindow",
        L"SysDragImage",
        L"tooltips_class32",
        L"DV2ControlHost",
        L"Shell_LightDismissOverlay",
    };
    wchar_t buf[128];
    if (!GetClassNameW(root, buf, _countof(buf))) return true;
    for (auto* c : kClasses)
        if (wcscmp(buf, c) == 0) return true;
    return false;
}

// The window our tiles should be inserted *after* (i.e. directly below), so
// that they end up directly above the desktop host.
static HWND ZInsertAfter() {
    HWND host = FindDesktopHost();
    if (!host) return HWND_BOTTOM;
    HWND prev = GetWindow(host, GW_HWNDPREV);
    while (prev && IsOurWindow(prev)) prev = GetWindow(prev, GW_HWNDPREV);
    if (!prev) return HWND_TOP;
    bool prevTopmost = (GetWindowLongW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    bool hostTopmost = (GetWindowLongW(host, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (prevTopmost && !hostTopmost) return HWND_TOP;
    return prev;
}

static void PlaceTilesAboveDesktop() {
    if (g_overlay) return;
    HWND after = ZInsertAfter();
    g_allowZ++;
    for (auto& f : g_folders) {
        if (!f->hwnd || !f->shown) continue;
        SetWindowPos(f->hwnd, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    g_allowZ--;
}

// ---------------------------------------------------------------------------
// Pixel helpers: blur, bitmaps
// ---------------------------------------------------------------------------

static void BoxBlurPass(const uint32_t* src, uint32_t* dst, int w, int h, int srcStride, int dstStride, int r, bool horizontal) {
    // Box blur along one axis on premultiplied ARGB. Edge pixels are clamped.
    int len = horizontal ? w : h;
    int lines = horizontal ? h : w;
    int div = 2 * r + 1;
    for (int line = 0; line < lines; line++) {
        auto at = [&](int i) -> uint32_t {
            i = i < 0 ? 0 : (i >= len ? len - 1 : i);
            return horizontal ? src[line * srcStride + i] : src[i * srcStride + line];
        };
        uint32_t sa = 0, sr = 0, sg = 0, sb = 0;
        for (int i = -r; i <= r; i++) {
            uint32_t p = at(i);
            sa += p >> 24;
            sr += (p >> 16) & 0xFF;
            sg += (p >> 8) & 0xFF;
            sb += p & 0xFF;
        }
        for (int i = 0; i < len; i++) {
            uint32_t v = ((sa / div) << 24) | ((sr / div) << 16) | ((sg / div) << 8) | (sb / div);
            if (horizontal)
                dst[line * dstStride + i] = v;
            else
                dst[i * dstStride + line] = v;
            uint32_t pOut = at(i - r);
            uint32_t pIn = at(i + r + 1);
            sa += (pIn >> 24) - (pOut >> 24);
            sr += ((pIn >> 16) & 0xFF) - ((pOut >> 16) & 0xFF);
            sg += ((pIn >> 8) & 0xFF) - ((pOut >> 8) & 0xFF);
            sb += (pIn & 0xFF) - (pOut & 0xFF);
        }
    }
}

// Approximate gaussian blur (three box passes) in place. `stride` is in pixels.
static void BlurPixels(uint32_t* px, int w, int h, int stride, int radius) {
    if (radius <= 0 || w <= 0 || h <= 0) return;
    int r = std::max(1, radius / 2);
    std::vector<uint32_t> tmp((size_t)w * h);
    for (int pass = 0; pass < 3; pass++) {
        BoxBlurPass(px, tmp.data(), w, h, stride, w, r, true);
        BoxBlurPass(tmp.data(), px, w, h, w, stride, r, false);
    }
}

static void BlurBitmap(Gdiplus::Bitmap* bmp, int radius) {
    Gdiplus::Rect rc(0, 0, (INT)bmp->GetWidth(), (INT)bmp->GetHeight());
    Gdiplus::BitmapData data;
    if (bmp->LockBits(&rc, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &data) != Gdiplus::Ok) return;
    BlurPixels((uint32_t*)data.Scan0, rc.Width, rc.Height, data.Stride / 4, radius);
    bmp->UnlockBits(&data);
}

// Makes a GDI+ bitmap (owned copy, PARGB) out of 32-bit top-down pixels.
static Gdiplus::Bitmap* BitmapFromPixels(const uint32_t* px, int w, int h) {
    auto* bmp = new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB);
    if (bmp->GetLastStatus() != Gdiplus::Ok) {
        delete bmp;
        return nullptr;
    }
    Gdiplus::Rect rc(0, 0, w, h);
    Gdiplus::BitmapData data;
    if (bmp->LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &data) == Gdiplus::Ok) {
        for (int y = 0; y < h; y++) memcpy((BYTE*)data.Scan0 + y * data.Stride, px + (size_t)y * w, (size_t)w * 4);
        bmp->UnlockBits(&data);
    }
    return bmp;
}

// Normalizes alpha: all-zero alpha means opaque; straight alpha gets premultiplied.
static void FixupAlpha(std::vector<uint32_t>& px) {
    bool anyAlpha = false, straight = false;
    for (uint32_t p : px) {
        uint32_t a = p >> 24;
        if (a) anyAlpha = true;
        if (((p >> 16) & 0xFF) > a || ((p >> 8) & 0xFF) > a || (p & 0xFF) > a) straight = true;
    }
    if (!anyAlpha) {
        for (auto& p : px) p |= 0xFF000000;
        return;
    }
    if (straight) {
        for (auto& p : px) {
            uint32_t a = p >> 24;
            uint32_t r = ((p >> 16) & 0xFF) * a / 255, g = ((p >> 8) & 0xFF) * a / 255, b = (p & 0xFF) * a / 255;
            p = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
}

static Gdiplus::Bitmap* BitmapFromHBITMAP(HBITMAP hb) {
    BITMAP bm = {};
    if (!GetObjectW(hb, sizeof(bm), &bm) || bm.bmWidth <= 0 || bm.bmHeight == 0) return nullptr;
    int w = bm.bmWidth, h = std::abs(bm.bmHeight);
    std::vector<uint32_t> px((size_t)w * h);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = GetDC(nullptr);
    int lines = GetDIBits(dc, hb, 0, h, px.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    if (lines != h) return nullptr;
    FixupAlpha(px);
    return BitmapFromPixels(px.data(), w, h);
}

static Gdiplus::Bitmap* BitmapFromHICON(HICON icon, int size) {
    Surface s;
    if (!s.Ensure(size, size)) return nullptr;
    memset(s.bits, 0, (size_t)size * size * 4);
    DrawIconEx(s.dc, 0, 0, icon, size, size, 0, nullptr, DI_NORMAL);
    std::vector<uint32_t> px(s.bits, s.bits + (size_t)size * size);
    bool anyAlpha = false;
    for (uint32_t p : px)
        if (p >> 24) {
            anyAlpha = true;
            break;
        }
    if (!anyAlpha) {
        // Legacy icon without alpha: build alpha from the AND mask.
        Surface m;
        if (m.Ensure(size, size)) {
            memset(m.bits, 0, (size_t)size * size * 4);
            DrawIconEx(m.dc, 0, 0, icon, size, size, 0, nullptr, DI_MASK);
            for (size_t i = 0; i < px.size(); i++) {
                bool transparent = (m.bits[i] & 0xFFFFFF) != 0;
                px[i] = transparent ? 0 : (px[i] | 0xFF000000);
            }
            m.Destroy();
        }
    }
    s.Destroy();
    return BitmapFromPixels(px.data(), size, size);
}

// ---------------------------------------------------------------------------
// Icon cache
// ---------------------------------------------------------------------------

static std::map<std::wstring, std::unique_ptr<Gdiplus::Bitmap>> g_iconCache;

static void ClearIconCache() {
    g_iconCache.clear();
}

static Gdiplus::Bitmap* LoadShellItemBitmap(const std::wstring& path, int px) {
    IShellItem* item = nullptr;
    if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, kIID_IShellItem, (void**)&item))) return nullptr;
    Gdiplus::Bitmap* result = nullptr;
    IShellItemImageFactory* factory = nullptr;
    if (SUCCEEDED(item->QueryInterface(kIID_IShellItemImageFactory, (void**)&factory))) {
        SIZE sz = {px, px};
        HBITMAP hb = nullptr;
        HRESULT hr = factory->GetImage(sz, SIIGBF_RESIZETOFIT, &hb);
        if (FAILED(hr) || !hb) hr = factory->GetImage(sz, SIIGBF_ICONONLY, &hb);
        if (SUCCEEDED(hr) && hb) {
            result = BitmapFromHBITMAP(hb);
            DeleteObject(hb);
        }
        factory->Release();
    }
    item->Release();
    return result;
}

using SHDefExtractIconW_t = HRESULT(WINAPI*)(LPCWSTR, int, UINT, HICON*, HICON*, UINT);

static Gdiplus::Bitmap* LoadIconResourceBitmap(const std::wstring& file, int index, int px) {
    wchar_t expanded[MAX_PATH * 2];
    if (!ExpandEnvironmentStringsW(file.c_str(), expanded, _countof(expanded))) return nullptr;
    static auto pExtract = (SHDefExtractIconW_t)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHDefExtractIconW");
    HICON icon = nullptr;
    if (pExtract) pExtract(expanded, index, 0, &icon, nullptr, (UINT)MAKELONG(px, px));
    if (!icon) {
        ExtractIconExW(expanded, index, &icon, nullptr, 1);
    }
    if (!icon) return nullptr;
    Gdiplus::Bitmap* bmp = BitmapFromHICON(icon, px);
    DestroyIcon(icon);
    return bmp;
}

static bool IsImageFile(const std::wstring& path) {
    const wchar_t* ext = PathFindExtensionW(path.c_str());
    static const wchar_t* const kExts[] = {L".png", L".jpg", L".jpeg", L".bmp", L".gif", L".tif", L".tiff"};
    for (auto* e : kExts)
        if (_wcsicmp(ext, e) == 0) return true;
    return false;
}

static Gdiplus::Bitmap* CacheLookup(const std::wstring& key, bool* found) {
    auto it = g_iconCache.find(key);
    *found = it != g_iconCache.end();
    return *found ? it->second.get() : nullptr;
}

static Gdiplus::Bitmap* GetItemIcon(const std::wstring& path, int px) {
    std::wstring key = L"item|" + std::to_wstring(px) + L"|" + path;
    bool found;
    Gdiplus::Bitmap* b = CacheLookup(key, &found);
    if (found) return b;
    b = LoadShellItemBitmap(path, px);
    g_iconCache[key].reset(b);
    return b;
}

static Gdiplus::Bitmap* GetFolderStockIcon(int px) {
    std::wstring key = L"stock|" + std::to_wstring(px);
    bool found;
    Gdiplus::Bitmap* b = CacheLookup(key, &found);
    if (found) return b;
    SHSTOCKICONINFO sii = {sizeof(sii)};
    if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICONLOCATION, &sii))) b = LoadIconResourceBitmap(sii.szPath, sii.iIcon, px);
    g_iconCache[key].reset(b);
    return b;
}

static Gdiplus::Bitmap* GetCustomIcon(const FFolder* f, int px) {
    std::wstring key = L"custom|" + std::to_wstring(px) + L"|" + std::to_wstring(f->iconIndex) + L"|" + f->icon;
    bool found;
    Gdiplus::Bitmap* b = CacheLookup(key, &found);
    if (found) return b;
    if (IsImageFile(f->icon)) {
        std::unique_ptr<Gdiplus::Bitmap> src(Gdiplus::Bitmap::FromFile(f->icon.c_str()));
        if (src && src->GetLastStatus() == Gdiplus::Ok && src->GetWidth() > 0) {
            b = new Gdiplus::Bitmap(px, px, PixelFormat32bppPARGB);
            Gdiplus::Graphics g(b);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            float sw = (float)src->GetWidth(), sh = (float)src->GetHeight();
            float scale = std::min(px / sw, px / sh);
            float dw = sw * scale, dh = sh * scale;
            g.DrawImage(src.get(), Gdiplus::RectF((px - dw) / 2, (px - dh) / 2, dw, dh));
        }
    } else {
        b = LoadIconResourceBitmap(f->icon, f->iconIndex, px);
    }
    g_iconCache[key].reset(b);
    return b;
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------

static Gdiplus::Color ColorA(COLORREF c, int alpha) {
    return Gdiplus::Color((BYTE)Clamp(alpha, 0, 255), GetRValue(c), GetGValue(c), GetBValue(c));
}

static void AddRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius) {
    radius = std::min(radius, std::min(r.Width, r.Height) / 2);
    if (radius < 0.5f) {
        path.AddRectangle(r);
        return;
    }
    float d = radius * 2;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

static void SetupGraphics(Gdiplus::Graphics& g) {
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
}

static void DrawSoftShadow(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius, int blur, float offsetY, int alpha) {
    if (blur < 1) blur = 1;
    int pad = blur * 2;
    int w = (int)std::ceil(r.Width) + pad * 2, h = (int)std::ceil(r.Height) + pad * 2;
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192) return;
    Gdiplus::Bitmap shadow(w, h, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics sg(&shadow);
        sg.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        sg.Clear(Gdiplus::Color(0, 0, 0, 0));
        Gdiplus::GraphicsPath p;
        AddRoundRect(p, Gdiplus::RectF((float)pad, (float)pad, r.Width, r.Height), radius);
        Gdiplus::SolidBrush br(Gdiplus::Color((BYTE)alpha, 0, 0, 0));
        sg.FillPath(&br, &p);
    }
    BlurBitmap(&shadow, blur);
    g.DrawImage(&shadow, r.X - pad, r.Y - pad + offsetY, (float)w, (float)h);
}

struct TextOpts {
    float px = 12;
    bool bold = false;
    bool center = true;
    int lines = 2;
    bool shadow = false;
};

static void DrawText2(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& rc, COLORREF color, int alpha, const TextOpts& o) {
    if (text.empty()) return;
    Gdiplus::FontFamily family(L"Segoe UI");
    Gdiplus::Font font(&family, o.px, o.bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat fmt;
    INT flags = Gdiplus::StringFormatFlagsLineLimit;
    if (IsRtlText(text)) flags |= Gdiplus::StringFormatFlagsDirectionRightToLeft;
    if (o.lines <= 1) flags |= Gdiplus::StringFormatFlagsNoWrap;
    fmt.SetFormatFlags(flags);
    fmt.SetAlignment(o.center ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentNear);
    fmt.SetLineAlignment(o.lines <= 1 ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentNear);
    fmt.SetTrimming(o.lines <= 1 ? Gdiplus::StringTrimmingEllipsisCharacter : Gdiplus::StringTrimmingEllipsisWord);
    float lineH = o.px * 1.36f;
    Gdiplus::RectF box = rc;
    if (o.lines > 1) box.Height = std::min(rc.Height, lineH * o.lines + 1);

    if (o.shadow) {
        int pad = (int)std::ceil(o.px / 2);
        int w = (int)std::ceil(box.Width) + pad * 2, h = (int)std::ceil(box.Height) + pad * 2;
        if (w > 0 && h > 0) {
            Gdiplus::Bitmap sb(w, h, PixelFormat32bppPARGB);
            {
                Gdiplus::Graphics sg(&sb);
                sg.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
                sg.Clear(Gdiplus::Color(0, 0, 0, 0));
                Gdiplus::SolidBrush black(Gdiplus::Color(230, 0, 0, 0));
                sg.DrawString(text.c_str(), -1, &font, Gdiplus::RectF((float)pad, (float)pad, box.Width, box.Height), &fmt, &black);
            }
            BlurBitmap(&sb, std::max(2, (int)(o.px / 5)));
            g.DrawImage(&sb, box.X - pad, box.Y - pad + o.px / 12, (float)w, (float)h);
        }
    }
    Gdiplus::SolidBrush brush(ColorA(color, alpha));
    g.DrawString(text.c_str(), -1, &font, box, &fmt, &brush);
}

static void DrawBitmapFit(Gdiplus::Graphics& g, Gdiplus::Bitmap* bmp, const Gdiplus::RectF& r, float alpha = 1.0f) {
    if (!bmp) return;
    float sw = (float)bmp->GetWidth(), sh = (float)bmp->GetHeight();
    if (sw <= 0 || sh <= 0) return;
    float scale = std::min(r.Width / sw, r.Height / sh);
    float dw = sw * scale, dh = sh * scale;
    Gdiplus::RectF dst(r.X + (r.Width - dw) / 2, r.Y + (r.Height - dh) / 2, dw, dh);
    if (alpha >= 0.999f) {
        g.DrawImage(bmp, dst);
        return;
    }
    Gdiplus::ColorMatrix cm = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, alpha, 0}, {0, 0, 0, 0, 1}}};
    Gdiplus::ImageAttributes ia;
    ia.SetColorMatrix(&cm);
    g.DrawImage(bmp, dst, 0, 0, sw, sh, Gdiplus::UnitPixel, &ia);
}

static void Present(HWND hwnd, Surface& s, const RECT& rc, int alpha) {
    POINT dst = {rc.left, rc.top};
    SIZE size = {s.w, s.h};
    POINT src = {0, 0};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, (BYTE)Clamp(alpha, 0, 255), AC_SRC_ALPHA};
    HDC screen = GetDC(nullptr);
    UpdateLayeredWindow(hwnd, screen, &dst, &size, s.dc, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(nullptr, screen);
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

static std::wstring DataDirectory() {
#ifndef FF_STANDALONE
    wchar_t buf[MAX_PATH * 2] = {};
    if (Wh_GetModStoragePath(buf, _countof(buf)) && buf[0]) return buf;
#endif
    PWSTR local = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
        dir = local;
        dir += L"\\FloatingFolders";
    }
    CoTaskMemFree(local);
    return dir;
}


#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// Standalone settings file
// ---------------------------------------------------------------------------

static JVal g_settingsFile;
static std::wstring g_settingsPath;

static const char kDefaultSettings[] = R"({
  "language": "auto",
  "visibilityMode": "desktopLayer",
  "enabled": true,
  "appearance.opacity": 55,
  "appearance.blurRadius": 24,
  "appearance.backgroundColor": "#202428",
  "appearance.textColor": "#FFFFFF",
  "appearance.iconSize": 48,
  "appearance.iconSpacing": 14,
  "appearance.cornerRadius": 22,
  "appearance.tileSize": 64,
  "appearance.shadow": true,
  "appearance.animations": true,
  "appearance.animationDuration": 180,
  "appearance.showLabels": true,
  "behavior.openFolderWith": "doubleClick",
  "behavior.launchItemWith": "doubleClick",
  "behavior.closeAfterLaunch": true,
  "autoUpdate": true,
  "theme": "auto",
  "appearance.bubbleShape": "rounded",
  "hotkey": "Ctrl+Alt+F"
}
)";

static void LoadSettingsFile() {
    g_settingsFile = JVal();
    if (g_settingsPath.empty()) return;
    if (GetFileAttributesW(g_settingsPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HANDLE h = CreateFileW(g_settingsPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(h, kDefaultSettings, (DWORD)(sizeof(kDefaultSettings) - 1), &written, nullptr);
            CloseHandle(h);
        }
    }
    HANDLE h = CreateFileW(g_settingsPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string data(64 * 1024, '\0');
    DWORD read = 0;
    ReadFile(h, data.data(), (DWORD)data.size(), &read, nullptr);
    CloseHandle(h);
    data.resize(read);
    JVal v;
    if (JParser(FromUtf8(data)).Parse(&v) && v.t == JVal::Obj) g_settingsFile = std::move(v);
    else FFLOG(L"settings.json couldn't be parsed; using defaults");
}

static int StandaloneSettingInt(const wchar_t* name, int def) {
    const JVal* v = g_settingsFile.Get(name);
    if (!v) return def;
    if (v->t == JVal::Bool) return v->b ? 1 : 0;
    if (v->t == JVal::Num) return (int)std::lround(v->n);
    return def;
}

static std::wstring StandaloneSettingStr(const wchar_t* name, const wchar_t* def) {
    const JVal* v = g_settingsFile.Get(name);
    return (v && v->t == JVal::Str) ? v->s : std::wstring(def);
}

static void OpenSettingsFile() {
    LoadSettingsFile();  // makes sure the file exists
    ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + g_settingsPath + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}
#endif

static void SaveData() {
    if (g_dataPath.empty()) return;
    std::wstring j = L"{\n  \"version\": 1,\n";
    j += L"  \"nextId\": " + std::to_wstring(g_nextId) + L",\n";
    j += L"  \"resetLatch\": " + std::wstring(g_resetLatch ? L"true" : L"false") + L",\n";
    // Snapshot of the appearance settings in use (informational; Windhawk's
    // settings remain the source of truth).
    wchar_t buf[512];
    swprintf(buf, _countof(buf),
             L"  \"appearance\": {\"opacity\": %d, \"blurRadius\": %d, \"backgroundColor\": \"#%02X%02X%02X\", "
             L"\"textColor\": \"#%02X%02X%02X\", \"iconSize\": %d, \"iconSpacing\": %d, \"cornerRadius\": %d, "
             L"\"tileSize\": %d, \"shadow\": %ls, \"animations\": %ls},\n",
             g_settings.opacity, g_settings.blurRadius, GetRValue(g_settings.bgColor), GetGValue(g_settings.bgColor),
             GetBValue(g_settings.bgColor), GetRValue(g_settings.textColor), GetGValue(g_settings.textColor),
             GetBValue(g_settings.textColor), g_settings.iconSize, g_settings.iconSpacing, g_settings.cornerRadius,
             g_settings.tileSize, g_settings.shadow ? L"true" : L"false", g_settings.animations ? L"true" : L"false");
    j += buf;
    j += L"  \"folders\": [";
    for (size_t i = 0; i < g_folders.size(); i++) {
        const FFolder* f = g_folders[i].get();
        j += i ? L",\n    {" : L"\n    {";
        j += L"\"id\": " + std::to_wstring(f->id) + L", \"name\": ";
        JEscape(j, f->name);
        j += L", \"x\": " + std::to_wstring(f->x) + L", \"y\": " + std::to_wstring(f->y);
        j += L", \"tileSize\": " + std::to_wstring(f->tileSize);
        j += L", \"panelWidth\": " + std::to_wstring(f->panelW) + L", \"panelHeight\": " + std::to_wstring(f->panelH);
        j += L", \"icon\": ";
        JEscape(j, f->icon);
        j += L", \"iconIndex\": " + std::to_wstring(f->iconIndex);
        j += L", \"locked\": " + std::wstring(f->locked ? L"true" : L"false");
        j += L", \"panelAuto\": " + std::wstring(f->panelAuto ? L"true" : L"false");
        j += L", \"linkedPath\": ";
        JEscape(j, f->linkedPath);
        j += L", \"shape\": ";
        JEscape(j, f->shape);
        wchar_t colorHex[16] = L"";
        if (f->hasColor) swprintf(colorHex, 16, L"#%02X%02X%02X", GetRValue(f->color), GetGValue(f->color), GetBValue(f->color));
        j += L", \"color\": ";
        JEscape(j, colorHex);
        j += L",\n     \"items\": [";
        for (size_t k = 0; k < f->items.size(); k++) {
            j += k ? L",\n       {\"path\": " : L"\n       {\"path\": ";
            JEscape(j, f->items[k].path);
            j += L", \"name\": ";
            JEscape(j, f->items[k].name);
            j += L"}";
        }
        j += f->items.empty() ? L"]}" : L"\n     ]}";
    }
    j += g_folders.empty() ? L"]\n}\n" : L"\n  ]\n}\n";

    std::string utf8 = ToUtf8(j);
    std::wstring tmp = g_dataPath + L".tmp";
    HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        FFLOG(L"Can't write %ls (%u)", tmp.c_str(), GetLastError());
        return;
    }
    DWORD written = 0;
    BOOL ok = WriteFile(file, utf8.data(), (DWORD)utf8.size(), &written, nullptr) && written == utf8.size();
    FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExW(tmp.c_str(), g_dataPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        FFLOG(L"Saving %ls failed (%u)", g_dataPath.c_str(), GetLastError());
        DeleteFileW(tmp.c_str());
        return;
    }
    FFLOG(L"Saved %u folders", (unsigned)g_folders.size());
}

static std::unique_ptr<FFolder> NewFolderData(const std::wstring& name) {
    auto f = std::make_unique<FFolder>();
    f->id = g_nextId++;
    f->name = name;
    f->tileSize = g_settings.tileSize;
    return f;
}

static void DefaultPosition(FFolder* f, int index) {
    POINT origin = {0, 0};
    HMONITOR mon = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    int dpi = MonitorDpi(mon);
    // Desktop icons fill columns from the left (or the right on RTL systems),
    // so start in the middle of the screen and step sideways from there.
    int cx = (mi.rcWork.left + mi.rcWork.right) / 2;
    int step = Sc(120, dpi);
    int slot = index % 7;
    int offset = (slot + 1) / 2 * step * (slot % 2 ? 1 : -1);
    f->x = cx - Sc(50, dpi) + offset;
    f->y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top) / 4 + Sc(140, dpi) * (index / 7 % 3);
}

// Returns false if the file exists but can't be parsed.
static bool LoadData() {
    g_folders.clear();
    HANDLE file = CreateFileW(g_dataPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return true;  // first run
    LARGE_INTEGER size = {};
    GetFileSizeEx(file, &size);
    std::string data;
    if (size.QuadPart > 0 && size.QuadPart < 64 * 1024 * 1024) {
        data.resize((size_t)size.QuadPart);
        DWORD read = 0;
        if (!ReadFile(file, data.data(), (DWORD)data.size(), &read, nullptr)) read = 0;
        data.resize(read);
    }
    CloseHandle(file);
    std::wstring text = FromUtf8(data);
    JVal root;
    if (!JParser(text).Parse(&root) || root.t != JVal::Obj) return false;
    g_nextId = std::max(1, root.IntOr(L"nextId", 1));
    g_resetLatch = root.BoolOr(L"resetLatch", false);
    const JVal* folders = root.Get(L"folders");
    if (folders && folders->t == JVal::Arr) {
        for (const JVal& jf : folders->a) {
            if (jf.t != JVal::Obj) continue;
            auto f = std::make_unique<FFolder>();
            f->id = jf.IntOr(L"id", 0);
            if (f->id <= 0 || FindFolder(f->id)) f->id = g_nextId;
            g_nextId = std::max(g_nextId, f->id + 1);
            f->name = jf.StrOr(L"name", Str(S_DefaultName));
            f->x = jf.IntOr(L"x", 100);
            f->y = jf.IntOr(L"y", 100);
            f->tileSize = Clamp(jf.IntOr(L"tileSize", g_settings.tileSize), 32, 256);
            f->panelW = Clamp(jf.IntOr(L"panelWidth", 380), 200, 2000);
            f->panelH = Clamp(jf.IntOr(L"panelHeight", 340), 160, 2000);
            f->icon = jf.StrOr(L"icon", L"");
            f->iconIndex = jf.IntOr(L"iconIndex", 0);
            f->locked = jf.BoolOr(L"locked", false);
            f->panelAuto = jf.BoolOr(L"panelAuto", true);
            f->linkedPath = jf.StrOr(L"linkedPath", L"");
            f->shape = jf.StrOr(L"shape", L"");
            f->hasColor = ParseColor(jf.StrOr(L"color", L""), &f->color);
            const JVal* items = jf.Get(L"items");
            if (items && items->t == JVal::Arr) {
                for (const JVal& ji : items->a) {
                    if (ji.t != JVal::Obj) continue;
                    Item it;
                    it.path = ji.StrOr(L"path", L"");
                    it.name = ji.StrOr(L"name", L"");
                    if (!it.path.empty()) f->items.push_back(std::move(it));
                }
            }
            g_folders.push_back(std::move(f));
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Shell item helpers
// ---------------------------------------------------------------------------

static bool ItemFromShellItem(IShellItem* si, Item* out) {
    PWSTR parsing = nullptr;
    if (FAILED(si->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &parsing)) || !parsing) return false;
    out->path = parsing;
    CoTaskMemFree(parsing);
    PWSTR display = nullptr;
    if (SUCCEEDED(si->GetDisplayName(SIGDN_NORMALDISPLAY, &display)) && display) {
        out->name = display;
        CoTaskMemFree(display);
    } else {
        out->name = PathFindFileNameW(out->path.c_str());
    }
    return true;
}

static std::vector<Item> ItemsFromArray(IShellItemArray* arr) {
    std::vector<Item> result;
    DWORD count = 0;
    if (FAILED(arr->GetCount(&count))) return result;
    for (DWORD i = 0; i < count && i < 1000; i++) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(arr->GetItemAt(i, &si))) {
            Item it;
            if (ItemFromShellItem(si, &it)) result.push_back(std::move(it));
            si->Release();
        }
    }
    return result;
}

static int InsertItems(FFolder* f, std::vector<Item> items, int index) {
    if (index < 0 || index > (int)f->items.size()) index = (int)f->items.size();
    int added = 0;
    for (auto& it : items) {
        bool dup = false;
        for (auto& existing : f->items)
            if (_wcsicmp(existing.path.c_str(), it.path.c_str()) == 0) dup = true;
        if (dup) continue;
        f->items.insert(f->items.begin() + index + added, std::move(it));
        added++;
    }
    return added;
}

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------

static void TileLayout(FFolder* f);
static void TileRender(FFolder* f);
static void TilePresent(FFolder* f);
static void TileRefresh(FFolder* f);
static void UpdateVisibility(bool animate);
static void OpenPanel(FFolder* f);
static void ClosePanel(bool animate);
static bool PanelIsOpenFor(const FFolder* f);
static void PanelRefresh();
static void PanelSetDropIndex(int index);
static int PanelIndexFromScreenPoint(POINT pt, bool forInsert);
static FFolder* PanelFolder();
static HWND PanelHwnd();
static void CreateFolderWindow(FFolder* f);
static void DestroyFolderWindow(FFolder* f);
static void BeginRename(FFolder* f, const RECT& screenRect, int dpi);
static void RenameFollowTile(const FFolder* f);
static void ShowTileMenu(FFolder* f, POINT pt);

// ---------------------------------------------------------------------------
// Folder storage: every floating folder is a real directory
// (%USERPROFILE%\Floating Folders\<id>). Dropping a file from the desktop moves
// the file itself into it; dragging it out moves it back.
// ---------------------------------------------------------------------------

static std::wstring g_storeRoot;
static std::wstring g_storeRootMovedFrom;
static std::wstring g_desktopDir, g_publicDesktopDir;

static std::wstring KnownFolderPath(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) r = p;
    CoTaskMemFree(p);
    return r;
}

static void InitStorePaths() {
    g_desktopDir = KnownFolderPath(FOLDERID_Desktop);
    g_publicDesktopDir = KnownFolderPath(FOLDERID_PublicDesktop);
    std::wstring profile = KnownFolderPath(FOLDERID_Profile);
    g_storeRoot = profile + L"\\DeskNest";
    // Renamed from "Floating Folders": move the old folder over once.
    std::wstring old = profile + L"\\Floating Folders";
    if (GetFileAttributesW(g_storeRoot.c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(old.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (MoveFileW(old.c_str(), g_storeRoot.c_str())) {
            g_storeRootMovedFrom = old;
            FFLOG(L"Moved %ls to %ls", old.c_str(), g_storeRoot.c_str());
        }
    }
}

// Item paths saved under the old folder name point into the new one.
static void FixMovedStorePaths() {
    if (g_storeRootMovedFrom.empty()) return;
    std::wstring prefix = g_storeRootMovedFrom + L"\\";
    for (auto& f : g_folders)
        for (auto& it : f->items)
            if (_wcsnicmp(it.path.c_str(), prefix.c_str(), prefix.size()) == 0) it.path = g_storeRoot + L"\\" + it.path.substr(prefix.size());
    MarkDirty();
}

static std::wstring FolderDir(const FFolder* f) {
    if (!f->linkedPath.empty()) return f->linkedPath;
    return g_storeRoot + L"\\" + std::to_wstring(f->id);
}

static bool EnsureFolderDir(const FFolder* f) {
    if (!f->linkedPath.empty()) return GetFileAttributesW(f->linkedPath.c_str()) != INVALID_FILE_ATTRIBUTES;
    std::wstring d = FolderDir(f);
    int r = SHCreateDirectoryExW(nullptr, d.c_str(), nullptr);
    return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
}

static bool SamePath(const std::wstring& a, const std::wstring& b) {
    return _wcsicmp(a.c_str(), b.c_str()) == 0;
}

static std::wstring ParentDir(const std::wstring& p) {
    size_t i = p.find_last_of(L'\\');
    return i == std::wstring::npos ? std::wstring() : p.substr(0, i);
}

static bool IsInDir(const std::wstring& path, const std::wstring& dir) {
    return !dir.empty() && SamePath(ParentDir(path), dir);
}

static bool IsDesktopDir(const std::wstring& dir) {
    return (!g_desktopDir.empty() && SamePath(dir, g_desktopDir)) || (!g_publicDesktopDir.empty() && SamePath(dir, g_publicDesktopDir));
}

static bool FileExists(const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static std::wstring DisplayNameOf(const std::wstring& path) {
    std::wstring name;
    IShellItem* si = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, kIID_IShellItem, (void**)&si))) {
        PWSTR d = nullptr;
        if (SUCCEEDED(si->GetDisplayName(SIGDN_NORMALDISPLAY, &d)) && d) {
            name = d;
            CoTaskMemFree(d);
        }
        si->Release();
    }
    if (name.empty()) name = PathFindFileNameW(path.c_str());
    return name;
}

static std::vector<std::wstring> ListDir(const std::wstring& dir) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        out.push_back(dir + L"\\" + fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    return out;
}

// Makes the item list match the folder's directory: entries whose file left
// the directory are dropped, files that appeared in it are appended.
static bool SyncFolderWithDir(FFolder* f) {
    std::wstring dir = FolderDir(f);
    bool changed = false;
    if (!f->linkedPath.empty()) {
        // A disk folder (e.g. Downloads): newest first, names as files.
        std::vector<std::pair<FILETIME, std::wstring>> files;
        for (auto& p : ListDir(dir)) {
            WIN32_FILE_ATTRIBUTE_DATA fa = {};
            GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fa);
            files.push_back({fa.ftLastWriteTime, p});
        }
        std::stable_sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return CompareFileTime(&a.first, &b.first) > 0; });
        std::vector<Item> items;
        for (auto& [t, p] : files) {
            std::wstring name = PathFindFileNameW(p.c_str());
            const wchar_t* ext = PathFindExtensionW(name.c_str());
            if (!_wcsicmp(ext, L".lnk") || !_wcsicmp(ext, L".url")) name.resize(name.size() - wcslen(ext));
            items.push_back({p, name});
        }
        bool same = items.size() == f->items.size();
        for (size_t i = 0; same && i < items.size(); i++) same = SamePath(items[i].path, f->items[i].path);
        if (!same) {
            f->items = std::move(items);
            MarkDirty();
        }
        return !same;
    }
    for (size_t i = 0; i < f->items.size();) {
        if (IsInDir(f->items[i].path, dir) && !FileExists(f->items[i].path)) {
            f->items.erase(f->items.begin() + i);
            changed = true;
        } else {
            i++;
        }
    }
    for (auto& p : ListDir(dir)) {
        bool known = false;
        for (auto& it : f->items)
            if (SamePath(it.path, p)) known = true;
        if (!known) {
            f->items.push_back({p, DisplayNameOf(p)});
            changed = true;
        }
    }
    if (changed) MarkDirty();
    return changed;
}

enum class FileOpKind { Move, Copy, Link };

struct OpItem {
    PIDLIST_ABSOLUTE pidl = nullptr;  // owned
    std::wstring fsPath;              // empty for virtual items (Start menu apps etc.)
    FileOpKind kind = FileOpKind::Move;
};

struct PendingOp {
    int folderId = 0;
    int index = -1;
    std::vector<OpItem> items;
    ~PendingOp() {
        for (auto& it : items)
            if (it.pidl) CoTaskMemFree(it.pidl);
    }
};
static std::vector<std::unique_ptr<PendingOp>> g_pendingOps;

static bool SameVolume(const std::wstring& a, const std::wstring& b) {
    wchar_t va[MAX_PATH] = {}, vb[MAX_PATH] = {};
    if (!GetVolumePathNameW(a.c_str(), va, MAX_PATH) || !GetVolumePathNameW(b.c_str(), vb, MAX_PATH)) return false;
    return _wcsicmp(va, vb) == 0;
}

// Explorer-like rules: from the desktop always move; Ctrl = copy, Alt or
// Ctrl+Shift = shortcut, Shift = move; programs get a shortcut; otherwise move
// on the same drive and copy across drives.
static FileOpKind ChooseKind(const std::wstring& fsPath, DWORD keys) {
    if (fsPath.empty()) return FileOpKind::Link;
    if ((keys & MK_ALT) || ((keys & MK_CONTROL) && (keys & MK_SHIFT))) return FileOpKind::Link;
    if (keys & MK_CONTROL) return FileOpKind::Copy;
    if (keys & MK_SHIFT) return FileOpKind::Move;
    if (IsDesktopDir(ParentDir(fsPath))) return FileOpKind::Move;
    if (_wcsicmp(PathFindExtensionW(fsPath.c_str()), L".exe") == 0) return FileOpKind::Link;
    return SameVolume(fsPath, g_storeRoot) ? FileOpKind::Move : FileOpKind::Copy;
}

static DWORD EffectForKind(FileOpKind k) {
    return k == FileOpKind::Move ? DROPEFFECT_MOVE : (k == FileOpKind::Copy ? DROPEFFECT_COPY : DROPEFFECT_LINK);
}

static std::wstring SafeFileName(std::wstring n) {
    for (auto& c : n)
        if (wcschr(L"\\/:*?\"<>|", c) || c < 0x20) c = L'_';
    while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back();
    return n.empty() ? std::wstring(L"Shortcut") : n;
}

static bool CreateShortcutIn(PIDLIST_ABSOLUTE pidl, const std::wstring& dir) {
    if (!pidl) return false;
    PWSTR name = nullptr;
    std::wstring base = L"Shortcut";
    if (SUCCEEDED(SHGetNameFromIDList(pidl, SIGDN_NORMALDISPLAY, &name)) && name) {
        base = SafeFileName(name);
        CoTaskMemFree(name);
    }
    std::wstring file = dir + L"\\" + base + L".lnk";
    for (int i = 2; FileExists(file) && i < 1000; i++) file = dir + L"\\" + base + L" (" + std::to_wstring(i) + L").lnk";
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, kIID_IShellLinkW, (void**)&link))) return false;
    bool ok = false;
    if (SUCCEEDED(link->SetIDList(pidl))) {
        IPersistFile* pf = nullptr;
        if (SUCCEEDED(link->QueryInterface(kIID_IPersistFile, (void**)&pf))) {
            ok = SUCCEEDED(pf->Save(file.c_str(), TRUE));
            pf->Release();
        }
    }
    link->Release();
    return ok;
}

enum class ShellOp { Move, Copy, Delete };

// Moves/copies/deletes files with the shell's own engine (progress UI,
// conflict handling, UAC prompts, undo, recycle bin).
static bool ShellFileOp(HWND owner, const std::vector<std::wstring>& paths, ShellOp op, const std::wstring& destDir) {
    if (paths.empty()) return true;
    IFileOperation* fo = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_FileOperation, nullptr, CLSCTX_ALL, kIID_IFileOperation, (void**)&fo))) return false;
    fo->SetOwnerWindow(owner);
    fo->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR | FOFX_ADDUNDORECORD | (op == ShellOp::Delete ? 0 : FOF_RENAMEONCOLLISION));
    IShellItem* dest = nullptr;
    if (op != ShellOp::Delete && FAILED(SHCreateItemFromParsingName(destDir.c_str(), nullptr, kIID_IShellItem, (void**)&dest))) {
        fo->Release();
        return false;
    }
    int queued = 0;
    for (auto& p : paths) {
        IShellItem* si = nullptr;
        if (FAILED(SHCreateItemFromParsingName(p.c_str(), nullptr, kIID_IShellItem, (void**)&si))) continue;
        HRESULT hr = op == ShellOp::Move ? fo->MoveItem(si, dest, nullptr, nullptr)
                     : op == ShellOp::Copy ? fo->CopyItem(si, dest, nullptr, nullptr)
                                           : fo->DeleteItem(si, nullptr);
        if (SUCCEEDED(hr)) queued++;
        si->Release();
    }
    HRESULT hr = S_OK;
    if (queued) {
        ModalScope modal;
        hr = fo->PerformOperations();
    }
    SafeRelease(dest);
    fo->Release();
    if (FAILED(hr)) FFLOG(L"File operation failed (0x%08X)", (unsigned)hr);
    return SUCCEEDED(hr);
}

static void SyncAllFolders() {
    for (auto& f : g_folders) {
        if (SyncFolderWithDir(f.get())) TileRefresh(f.get());
    }
}

// Runs a queued drop/add: moves, copies or creates shortcuts in the folder's
// directory, then inserts the new files at `index`.
static void RunPendingOp(PendingOp& op, HWND owner) {
    FFolder* f = FindFolder(op.folderId);
    if (!f || !EnsureFolderDir(f)) return;
    std::wstring dir = FolderDir(f);
    std::vector<std::wstring> before = ListDir(dir);
    std::vector<std::wstring> moves, copies;
    for (auto& it : op.items) {
        if (it.kind == FileOpKind::Link || it.fsPath.empty())
            CreateShortcutIn(it.pidl, dir);
        else if (IsInDir(it.fsPath, dir))
            continue;  // already in this folder
        else
            (it.kind == FileOpKind::Move ? moves : copies).push_back(it.fsPath);
    }
    ShellFileOp(owner, moves, ShellOp::Move, dir);
    if (!g_quitting) ShellFileOp(owner, copies, ShellOp::Copy, dir);
    f = FindFolder(op.folderId);
    if (!f) return;
    std::vector<Item> fresh;
    for (auto& p : ListDir(dir)) {
        bool old = false;
        for (auto& b : before)
            if (SamePath(b, p)) old = true;
        for (auto& it : f->items)
            if (SamePath(it.path, p)) old = true;
        if (!old) fresh.push_back({p, DisplayNameOf(p)});
    }
    // Keep the order of the dropped items where the names allow it.
    auto rank = [&](const Item& item) {
        std::wstring fn = PathFindFileNameW(item.path.c_str());
        for (size_t i = 0; i < op.items.size(); i++) {
            std::wstring src = op.items[i].fsPath.empty() ? std::wstring() : std::wstring(PathFindFileNameW(op.items[i].fsPath.c_str()));
            if (!src.empty() && _wcsnicmp(fn.c_str(), src.c_str(), std::min(fn.size(), src.size())) == 0) return (int)i;
        }
        return (int)op.items.size();
    };
    std::stable_sort(fresh.begin(), fresh.end(), [&](const Item& a, const Item& b) { return rank(a) < rank(b); });
    InsertItems(f, std::move(fresh), op.index);
    SyncAllFolders();  // a move between two floating folders empties the source
    MarkDirty();
    TileRefresh(f);
    PanelRefresh();
}

static void QueueOp(std::unique_ptr<PendingOp> op) {
    if (!op || op->items.empty()) return;
    g_pendingOps.push_back(std::move(op));
    PostMessageW(g_controller, WM_APP_FILEOP, 0, 0);
}

static OpItem OpItemFromPath(const std::wstring& path, FileOpKind kind) {
    OpItem it;
    SHParseDisplayName(path.c_str(), nullptr, &it.pidl, 0, nullptr);
    if (FileExists(path)) it.fsPath = path;
    it.kind = it.fsPath.empty() ? FileOpKind::Link : kind;
    return it;
}

// Moves every file of a folder to the desktop. Returns false if some stayed.
static bool EmptyFolderToDesktop(FFolder* f, HWND owner) {
    std::wstring dir = FolderDir(f);
    std::vector<std::wstring> files = ListDir(dir);
    if (!files.empty()) ShellFileOp(owner, files, ShellOp::Move, g_desktopDir);
    if (!ListDir(dir).empty()) return false;
    RemoveDirectoryW(dir.c_str());
    return true;
}

static DWORD GetPerformedEffect(IDataObject* data, DWORD fallback) {
    static CLIPFORMAT cf = (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_PERFORMEDDROPEFFECT);
    FORMATETC fe = {cf, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM sm = {};
    if (FAILED(data->GetData(&fe, &sm))) return fallback;
    DWORD v = fallback;
    if (void* p = GlobalLock(sm.hGlobal)) {
        v = *(DWORD*)p;
        GlobalUnlock(sm.hGlobal);
    }
    ReleaseStgMedium(&sm);
    return v;
}

static void SetDwordFormat(IDataObject* data, const wchar_t* format, DWORD value) {
    CLIPFORMAT cf = (CLIPFORMAT)RegisterClipboardFormatW(format);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (!h) return;
    *(DWORD*)GlobalLock(h) = value;
    GlobalUnlock(h);
    FORMATETC fe = {cf, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM sm = {};
    sm.tymed = TYMED_HGLOBAL;
    sm.hGlobal = h;
    if (FAILED(data->SetData(&fe, &sm, TRUE))) GlobalFree(h);
}

// ---------------------------------------------------------------------------
// OLE drag and drop
// ---------------------------------------------------------------------------

struct InternalDrag {
    bool active = false;
    int folderId = 0;
    std::wstring path;
    bool handled = false;
};
static InternalDrag g_drag;

class DropSource final : public IDropSource {
   public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, kIID_IUnknown) || IsEqualIID(riid, kIID_IDropSource)) {
            *ppv = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_;
        if (!r) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape, DWORD keys) override {
        if (escape || g_quitting) return DRAGDROP_S_CANCEL;
        if (!(keys & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }

   private:
    ULONG ref_ = 1;
};

enum class DropKind { Tile, Panel };

class DropTarget final : public IDropTarget {
   public:
    DropTarget(HWND hwnd, DropKind kind, int folderId) : hwnd_(hwnd), kind_(kind), folderId_(folderId) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, kIID_IUnknown) || IsEqualIID(riid, kIID_IDropTarget)) {
            *ppv = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_;
        if (!r) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keys, POINTL pt, DWORD* effect) override {
        accept_ = false;
        firstPath_.clear();
        if (g_drag.active) {
            accept_ = true;
        } else {
            IShellItemArray* arr = nullptr;
            if (SUCCEEDED(SHCreateShellItemArrayFromDataObject(data, kIID_IShellItemArray, (void**)&arr))) {
                DWORD count = 0;
                accept_ = SUCCEEDED(arr->GetCount(&count)) && count > 0;
                IShellItem* first = nullptr;
                if (accept_ && SUCCEEDED(arr->GetItemAt(0, &first))) {
                    PWSTR fs = nullptr;
                    if (SUCCEEDED(first->GetDisplayName(SIGDN_FILESYSPATH, &fs)) && fs) {
                        firstPath_ = fs;
                        CoTaskMemFree(fs);
                    }
                    first->Release();
                }
                arr->Release();
            }
        }
        *effect = Effect(*effect, keys);
        POINT p = {pt.x, pt.y};
        if (g_dropHelper) g_dropHelper->DragEnter(hwnd_, data, &p, *effect);
        Hover(p, true);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD keys, POINTL pt, DWORD* effect) override {
        *effect = Effect(*effect, keys);
        POINT p = {pt.x, pt.y};
        if (g_dropHelper) g_dropHelper->DragOver(&p, *effect);
        Hover(p, true);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        if (g_dropHelper) g_dropHelper->DragLeave();
        POINT p = {};
        Hover(p, false);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keys, POINTL pt, DWORD* effect) override {
        DWORD allowed = *effect;
        *effect = Effect(allowed, keys);
        POINT p = {pt.x, pt.y};
        if (g_dropHelper) g_dropHelper->Drop(data, &p, *effect);
        int index = -1;
        if (kind_ == DropKind::Panel) index = PanelIndexFromScreenPoint(p, true);
        Hover(p, false);
        if (!accept_) return S_OK;
        FFolder* target = FindFolder(folderId_);
        if (!target) return S_OK;

        if (g_drag.active) {
            g_drag.handled = true;
            FFolder* source = FindFolder(g_drag.folderId);
            if (!source) return S_OK;
            int srcIndex = -1;
            for (size_t i = 0; i < source->items.size(); i++)
                if (source->items[i].path == g_drag.path) srcIndex = (int)i;
            if (srcIndex < 0) return S_OK;
            if (source == target) {
                if (kind_ == DropKind::Panel && index >= 0) {
                    Item moved = source->items[srcIndex];
                    source->items.erase(source->items.begin() + srcIndex);
                    if (index > srcIndex) index--;
                    index = Clamp(index, 0, (int)source->items.size());
                    source->items.insert(source->items.begin() + index, std::move(moved));
                    MarkDirty();
                }
            } else if (IsInDir(source->items[srcIndex].path, FolderDir(source))) {
                // A real file: move it into the other folder's directory.
                auto op = std::make_unique<PendingOp>();
                op->folderId = target->id;
                op->index = index;
                op->items.push_back(OpItemFromPath(source->items[srcIndex].path, FileOpKind::Move));
                QueueOp(std::move(op));
            } else {
                Item moved = source->items[srcIndex];
                source->items.erase(source->items.begin() + srcIndex);
                std::vector<Item> one{moved};
                InsertItems(target, std::move(one), index);
                TileRefresh(source);
                MarkDirty();
            }
        } else {
            // Files from the desktop/Explorer: queue the move/copy and run it
            // after the drop returns (the drag source must not be blocked).
            // We do the move ourselves ("optimized move"), so report NONE as
            // the performed effect: the source must never delete anything.
            IShellItemArray* arr = nullptr;
            if (SUCCEEDED(SHCreateShellItemArrayFromDataObject(data, kIID_IShellItemArray, (void**)&arr))) {
                auto op = std::make_unique<PendingOp>();
                op->folderId = target->id;
                op->index = index;
                DWORD count = 0;
                arr->GetCount(&count);
                for (DWORD i = 0; i < count && i < 1000; i++) {
                    IShellItem* si = nullptr;
                    if (FAILED(arr->GetItemAt(i, &si))) continue;
                    OpItem it;
                    SHGetIDListFromObject(si, &it.pidl);
                    PWSTR fs = nullptr;
                    if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &fs)) && fs) {
                        it.fsPath = fs;
                        CoTaskMemFree(fs);
                    }
                    it.kind = ChooseKind(it.fsPath, keys);
                    if (*effect == DROPEFFECT_COPY && it.kind == FileOpKind::Move) it.kind = FileOpKind::Copy;
                    if (*effect == DROPEFFECT_LINK) it.kind = FileOpKind::Link;
                    si->Release();
                    if (it.pidl) op->items.push_back(std::move(it));
                }
                arr->Release();
                QueueOp(std::move(op));
            }
            if (*effect == DROPEFFECT_MOVE) {
                SetDwordFormat(data, CFSTR_PERFORMEDDROPEFFECT, DROPEFFECT_NONE);
                SetDwordFormat(data, CFSTR_LOGICALPERFORMEDDROPEFFECT, DROPEFFECT_MOVE);
                *effect = DROPEFFECT_NONE;
            }
        }
        TileRefresh(target);
        PanelRefresh();
        return S_OK;
    }

   private:
    DWORD Effect(DWORD allowed, DWORD keys) const {
        if (!accept_) return DROPEFFECT_NONE;
        if (g_drag.active) return (allowed & DROPEFFECT_MOVE) ? DROPEFFECT_MOVE : (allowed & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY);
        DWORD want = EffectForKind(ChooseKind(firstPath_, keys));
        if (allowed & want) return want;
        if (allowed & DROPEFFECT_COPY) return DROPEFFECT_COPY;
        if (allowed & DROPEFFECT_LINK) return DROPEFFECT_LINK;
        return DROPEFFECT_NONE;
    }
    void Hover(POINT screenPt, bool inside) {
        if (kind_ == DropKind::Tile) {
            FFolder* f = FindFolder(folderId_);
            bool over = inside && accept_;
            if (f && f->dragOver != over) {
                f->dragOver = over;
                TileRender(f);
                TilePresent(f);
            }
        } else {
            PanelSetDropIndex(inside && accept_ ? PanelIndexFromScreenPoint(screenPt, true) : -1);
        }
    }

    ULONG ref_ = 1;
    HWND hwnd_;
    DropKind kind_;
    int folderId_;
    bool accept_ = false;
    std::wstring firstPath_;
};

static void SetPreferredDropEffect(IDataObject* data, DWORD effect) {
    static CLIPFORMAT cf = (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (!h) return;
    *(DWORD*)GlobalLock(h) = effect;
    GlobalUnlock(h);
    FORMATETC fe = {cf, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM sm = {};
    sm.tymed = TYMED_HGLOBAL;
    sm.hGlobal = h;
    if (FAILED(data->SetData(&fe, &sm, TRUE))) GlobalFree(h);
}

static void SetDragImage(IDataObject* data, Gdiplus::Bitmap* icon, int px) {
    if (!icon) return;
    IDragSourceHelper* helper = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, kIID_IDragSourceHelper, (void**)&helper))) return;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = px;
    bi.bmiHeader.biHeight = -px;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP hb = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (hb) {
        memset(bits, 0, (size_t)px * px * 4);
        {
            Gdiplus::Bitmap canvas(px, px, px * 4, PixelFormat32bppPARGB, (BYTE*)bits);
            Gdiplus::Graphics g(&canvas);
            SetupGraphics(g);
            DrawBitmapFit(g, icon, Gdiplus::RectF(0, 0, (float)px, (float)px));
        }
        SHDRAGIMAGE di = {};
        di.sizeDragImage = {px, px};
        di.ptOffset = {px / 2, px / 2};
        di.hbmpDragImage = hb;
        di.crColorKey = CLR_NONE;
        if (FAILED(helper->InitializeFromBitmap(&di, data))) DeleteObject(hb);  // on success the helper owns it
    }
    helper->Release();
}

static void StartItemDrag(FFolder* f, int index, int iconPx) {
    if (index < 0 || index >= (int)f->items.size()) return;
    std::wstring path = f->items[index].path;
    IDataObject* data = nullptr;
    IShellItem* si = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, kIID_IShellItem, (void**)&si))) {
        si->BindToHandler(nullptr, kBHID_DataObject, kIID_IDataObject, (void**)&data);
        si->Release();
    }
    if (!data) {
        // Missing item: still allow reordering/moving between our folders.
        SHCreateDataObject(nullptr, 0, nullptr, nullptr, kIID_IDataObject, (void**)&data);
    }
    if (!data) return;
    bool inDir = IsInDir(path, FolderDir(f));
    SetPreferredDropEffect(data, inDir ? DROPEFFECT_MOVE : DROPEFFECT_LINK);
    SetDragImage(data, GetItemIcon(path, iconPx), iconPx);

    g_drag = {};
    g_drag.active = true;
    g_drag.folderId = f->id;
    g_drag.path = path;
    int folderId = f->id;
    DropSource* source = new DropSource();
    DWORD effect = DROPEFFECT_NONE;
    {
        ModalScope modal;
        DoDragDrop(data, source, DROPEFFECT_COPY | DROPEFFECT_LINK | (inDir ? DROPEFFECT_MOVE : 0), &effect);
    }
    source->Release();
    bool handled = g_drag.handled;
    g_drag = {};
    // A target that copied and asked us to finish the move (unoptimized move):
    // remove our copy (to the recycle bin). An optimized move already moved it.
    if (!g_quitting && !handled && inDir && effect == DROPEFFECT_MOVE && FileExists(path) &&
        GetPerformedEffect(data, DROPEFFECT_MOVE) == DROPEFFECT_MOVE) {
        ShellFileOp(g_controller, {path}, ShellOp::Delete, L"");
    }
    data->Release();

    // `f` may be gone if the folder was deleted meanwhile; look it up again.
    FFolder* src = FindFolder(folderId);
    if (!g_quitting && src && !handled) {
        if (SyncFolderWithDir(src)) TileRefresh(src);
        PanelRefresh();
    }
}

// ---------------------------------------------------------------------------
// Launching and item actions
// ---------------------------------------------------------------------------

static int MessageBoxRtl(HWND owner, const wchar_t* text, UINT type) {
    ModalScope modal;
    if (g_settings.hebrew) type |= MB_RTLREADING | MB_RIGHT;
    return MessageBoxW(owner, text, L"DeskNest", type);
}

static bool AskRemoveMissing(FFolder* f, const std::wstring& path, HWND owner) {
    std::wstring name;
    for (auto& it : f->items)
        if (it.path == path) name = it.name.empty() ? it.path : it.name;
    wchar_t msg[1024];
    swprintf(msg, _countof(msg), Str(S_Missing), name.c_str());
    if (MessageBoxRtl(owner, msg, MB_OKCANCEL | MB_ICONWARNING) != IDOK) return false;
    f = FindFolder(f->id);
    if (!f) return false;
    for (size_t i = 0; i < f->items.size(); i++) {
        if (f->items[i].path == path) {
            f->items.erase(f->items.begin() + i);
            MarkDirty();
            break;
        }
    }
    TileRefresh(f);
    PanelRefresh();
    return true;
}

static bool LaunchPath(const std::wstring& path, const wchar_t* verb, HWND owner) {
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (!PathExistsOrVirtual(path) || FAILED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)) || !pidl) return false;
    SHELLEXECUTEINFOW sei = {sizeof(sei)};
    sei.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_LOG_USAGE;
    sei.hwnd = owner;
    sei.lpVerb = verb;
    sei.lpIDList = pidl;
    sei.nShow = SW_SHOWNORMAL;
    BOOL ok;
    {
        ModalScope modal;
        ok = ShellExecuteExW(&sei);
    }
    DWORD err = GetLastError();
    CoTaskMemFree(pidl);
    if (!ok) FFLOG(L"ShellExecuteEx failed for %ls (%u)", path.c_str(), err);
    // A cancelled UAC prompt isn't a missing file.
    return ok || err == ERROR_CANCELLED;
}

static void OpenFileLocation(const std::wstring& path) {
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)) && pidl) {
        SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
        CoTaskMemFree(pidl);
    }
}

static std::vector<Item> PickItems(HWND owner, bool folders) {
    std::vector<Item> result;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, kIID_IFileOpenDialog, (void**)&dlg))) return result;
    FILEOPENDIALOGOPTIONS opts = 0;
    dlg->GetOptions(&opts);
    opts |= FOS_ALLOWMULTISELECT | FOS_NODEREFERENCELINKS | FOS_FORCESHOWHIDDEN;
    if (folders) opts |= FOS_PICKFOLDERS;
    dlg->SetOptions(opts);
    HRESULT hr;
    {
        ModalScope modal;
        hr = dlg->Show(owner);
    }
    if (SUCCEEDED(hr) && !g_quitting) {
        IShellItemArray* arr = nullptr;
        if (SUCCEEDED(dlg->GetResults(&arr))) {
            result = ItemsFromArray(arr);
            arr->Release();
        }
    }
    dlg->Release();
    return result;
}

static bool PickImageFile(HWND owner, std::wstring* out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, kIID_IFileOpenDialog, (void**)&dlg))) return false;
    COMDLG_FILTERSPEC spec[] = {{Str(S_Images), L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.ico;*.exe;*.dll"}};
    dlg->SetFileTypes(1, spec);
    FILEOPENDIALOGOPTIONS opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    HRESULT hr;
    {
        ModalScope modal;
        hr = dlg->Show(owner);
    }
    bool ok = false;
    if (SUCCEEDED(hr) && !g_quitting) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(dlg->GetResult(&si))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                *out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            si->Release();
        }
    }
    dlg->Release();
    return ok;
}

using PickIconDlg_t = int(WINAPI*)(HWND, PWSTR, UINT, int*);

static bool PickIconResource(HWND owner, std::wstring* path, int* index) {
    HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
    auto pick = (PickIconDlg_t)GetProcAddress(shell32, "PickIconDlg");
    if (!pick) pick = (PickIconDlg_t)GetProcAddress(shell32, MAKEINTRESOURCEA(62));
    if (!pick) return false;
    wchar_t buf[MAX_PATH] = L"%SystemRoot%\\System32\\imageres.dll";
    int idx = 0;
    if (!path->empty() && !IsImageFile(*path)) {
        wcsncpy_s(buf, MAX_PATH, path->c_str(), _TRUNCATE);
        idx = *index;
    }
    int ok;
    {
        ModalScope modal;
        ok = pick(owner, buf, MAX_PATH, &idx);
    }
    if (!ok || g_quitting) return false;
    *path = buf;
    *index = idx;
    return true;
}

// ---------------------------------------------------------------------------
// Tiles (folder bubbles on the desktop)
// ---------------------------------------------------------------------------

struct TileMetrics {
    int margin, bubble, gap, labelW, labelH, fontPx, w, h;
};

static TileMetrics ComputeTileMetrics(const FFolder* f, int dpi) {
    TileMetrics m;
    m.margin = Sc(g_settings.shadow ? 10 : 3, dpi);
    m.bubble = Sc(f->tileSize, dpi);
    m.fontPx = Sc(12, dpi);
    m.gap = Sc(5, dpi);
    m.labelW = std::max(m.bubble + Sc(24, dpi), Sc(86, dpi));
    m.labelH = g_settings.showLabels ? (int)std::ceil(m.fontPx * 1.36f * 2) + Sc(2, dpi) : 0;
    m.w = std::max(m.bubble, m.labelW) + m.margin * 2;
    m.h = m.margin * 2 + m.bubble + (g_settings.showLabels ? m.gap + m.labelH : 0);
    return m;
}

static void TileLayout(FFolder* f) {
    POINT probe = {f->x + 8, f->y + 8};
    HMONITOR mon = MonitorFromPoint(probe, MONITOR_DEFAULTTONEAREST);
    int dpi = MonitorDpi(mon);
    TileMetrics m = ComputeTileMetrics(f, dpi);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    RECT wa = mi.rcWork;
    int x = f->x, y = f->y;
    // Keep the bubble fully on its monitor's work area (the transparent margin
    // may stick out). Saved coordinates are left alone, so a folder returns to
    // its place when a disconnected monitor comes back.
    int minX = wa.left - m.margin - (m.w - 2 * m.margin - m.bubble) / 2;
    int maxX = wa.right - m.w + m.margin + (m.w - 2 * m.margin - m.bubble) / 2;
    int minY = wa.top - m.margin;
    int maxY = wa.bottom - m.h + m.margin;
    if (maxX >= minX) x = Clamp(x, minX, maxX);
    if (maxY >= minY) y = Clamp(y, minY, maxY);
    f->dpi = dpi;
    f->rc = {x, y, x + m.w, y + m.h};
    int bx = (m.w - m.bubble) / 2;
    f->bubble = {bx, m.margin, bx + m.bubble, m.margin + m.bubble};
    int lx = (m.w - m.labelW) / 2;
    f->label = {lx, f->bubble.bottom + m.gap, lx + m.labelW, f->bubble.bottom + m.gap + m.labelH};
}

static RECT TileGripRect(const FFolder* f) {
    int g = Sc(14, f->dpi);
    return {f->bubble.right - g, f->bubble.bottom - g, f->bubble.right + Sc(3, f->dpi), f->bubble.bottom + Sc(3, f->dpi)};
}

static COLORREF FolderColor(const FFolder* f) {
    if (f->hasColor) return f->color;
    if (g_settings.glass) return kPalette[(f->id - 1) % 8];
    return g_settings.bgColor;
}

static void TileRender(FFolder* f) {
    int w = f->rc.right - f->rc.left, h = f->rc.bottom - f->rc.top;
    if (!f->surf.Ensure(w, h)) return;
    // Alpha 1 everywhere so the whole tile (including gaps between the letters
    // of the label) receives mouse input.
    std::fill(f->surf.bits, f->surf.bits + (size_t)w * h, 0x01000000u);
    Gdiplus::Bitmap canvas(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)f->surf.bits);
    Gdiplus::Graphics g(&canvas);
    SetupGraphics(g);
    int dpi = f->dpi;

    Gdiplus::RectF b((float)f->bubble.left, (float)f->bubble.top, (float)(f->bubble.right - f->bubble.left), (float)(f->bubble.bottom - f->bubble.top));
    if (f->dragOver) b.Inflate(Scf(3, dpi), Scf(3, dpi));
    float radius = std::min((float)Sc(g_settings.cornerRadius, dpi) * b.Width / Sc(64, dpi), b.Width / 2);
    radius = std::min(radius, b.Width / 2);

    std::wstring shape = f->shape.empty() ? g_settings.bubbleShape : f->shape;
    bool noBackground = shape == L"none";
    if (shape == L"circle") radius = b.Width / 2;

    if (g_settings.shadow && !noBackground) DrawSoftShadow(g, b, radius, Sc(6, dpi), Scf(2, dpi), 90);

    Gdiplus::GraphicsPath path;
    if (shape == L"circle")
        path.AddEllipse(b);
    else
        AddRoundRect(path, b, radius);
    if (!noBackground) {
        COLORREF bubbleColor = FolderColor(f);
        int bgAlpha = (int)(g_settings.opacity * 2.55f);
        bgAlpha = std::max(bgAlpha, (f->hasColor || g_settings.glass) ? 170 : 40);
        Gdiplus::SolidBrush bg(ColorA(bubbleColor, bgAlpha));
        g.FillPath(&bg, &path);
    }
    if (f->hover || f->dragOver) {
        Gdiplus::SolidBrush hl(Gdiplus::Color(f->dragOver ? 60 : (noBackground ? 40 : 28), 255, 255, 255));
        g.FillPath(&hl, &path);
    }
    if (!noBackground || f->dragOver) {
        Gdiplus::Pen border(Gdiplus::Color(f->dragOver ? 160 : 55, 255, 255, 255), Scf(f->dragOver ? 2.0f : 1.0f, dpi));
        g.DrawPath(&border, &path);
    }

    // Contents: custom icon, a preview grid of items, or the stock folder icon.
    Gdiplus::Bitmap* custom = f->icon.empty() ? nullptr : GetCustomIcon(f, (int)(b.Width * 0.72f));
    if (custom) {
        float s = b.Width * 0.72f;
        DrawBitmapFit(g, custom, Gdiplus::RectF(b.X + (b.Width - s) / 2, b.Y + (b.Height - s) / 2, s, s));
    } else if (f->items.empty()) {
        float s = b.Width * 0.62f;
        DrawBitmapFit(g, GetFolderStockIcon((int)s), Gdiplus::RectF(b.X + (b.Width - s) / 2, b.Y + (b.Height - s) / 2, s, s));
    } else {
        int n = b.Width >= Sc(96, dpi) ? 3 : 2;
        float pad = b.Width * 0.14f;
        float gap = b.Width * 0.06f;
        float cell = (b.Width - pad * 2 - gap * (n - 1)) / n;
        int px = std::max(16, (int)std::ceil(cell));
        int count = std::min((int)f->items.size(), n * n);
        for (int i = 0; i < count; i++) {
            int r = i / n, c = i % n;
            if (IsRtlText(f->name) || g_settings.hebrew) c = n - 1 - c;
            Gdiplus::RectF cr(b.X + pad + c * (cell + gap), b.Y + pad + r * (cell + gap), cell, cell);
            Gdiplus::Bitmap* icon = GetItemIcon(f->items[i].path, px);
            if (icon)
                DrawBitmapFit(g, icon, cr);
            else {
                Gdiplus::SolidBrush ph(Gdiplus::Color(70, 255, 255, 255));
                Gdiplus::GraphicsPath pp;
                AddRoundRect(pp, cr, cell / 4);
                g.FillPath(&ph, &pp);
            }
        }
    }

    if (f->hover && !f->locked) {
        RECT gr = TileGripRect(f);
        Gdiplus::Pen gp(Gdiplus::Color(200, 255, 255, 255), Scf(1.6f, dpi));
        gp.SetStartCap(Gdiplus::LineCapRound);
        gp.SetEndCap(Gdiplus::LineCapRound);
        float x2 = b.X + b.Width - Scf(4, dpi), y2 = b.Y + b.Height - Scf(4, dpi);
        g.DrawLine(&gp, x2 - Scf(8, dpi), y2, x2, y2 - Scf(8, dpi));
        g.DrawLine(&gp, x2 - Scf(4, dpi), y2, x2, y2 - Scf(4, dpi));
        (void)gr;
    }
    if (f->locked && f->hover) {
        // Small lock badge.
        float s = Scf(14, dpi);
        Gdiplus::RectF lr(b.X + b.Width - s * 0.8f, b.Y - s * 0.2f, s, s);
        Gdiplus::SolidBrush lb(Gdiplus::Color(220, 30, 30, 30));
        g.FillEllipse(&lb, lr);
        Gdiplus::Pen lp(Gdiplus::Color(255, 255, 255, 255), Scf(1.2f, dpi));
        g.DrawRectangle(&lp, lr.X + s * 0.3f, lr.Y + s * 0.48f, s * 0.4f, s * 0.3f);
        g.DrawArc(&lp, lr.X + s * 0.36f, lr.Y + s * 0.26f, s * 0.28f, s * 0.36f, 180, 180);
    }

    if (g_settings.showLabels) {
        TextOpts o;
        o.px = (float)Sc(12, dpi);
        o.lines = 2;
        o.shadow = true;
        Gdiplus::RectF lr((float)f->label.left, (float)f->label.top, (float)(f->label.right - f->label.left), (float)(f->label.bottom - f->label.top));
        DrawText2(g, f->name, lr, RGB(255, 255, 255), 255, o);  // over the wallpaper, like desktop icon names
    }
}

static void TilePresent(FFolder* f) {
    if (f->hwnd && f->surf.dc) Present(f->hwnd, f->surf, f->rc, f->alpha);
}

static void TileRefresh(FFolder* f) {
    if (!f || !f->hwnd) return;
    TileLayout(f);
    TileRender(f);
    TilePresent(f);
    RenameFollowTile(f);
}

static void TileSetHover(FFolder* f, bool hover, bool grip) {
    if (f->hover == hover && f->hoverGrip == grip) return;
    f->hover = hover;
    f->hoverGrip = grip;
    TileRender(f);
    TilePresent(f);
}

static bool g_userHidden = false;
#ifdef FF_STANDALONE
static bool g_startWithNewFolder = false;  // DeskNest.exe --new-folder
#endif  // "Show folders" unchecked in the tray menu

static bool ShouldShowTiles() {
    if (g_overlay) return true;
    if (!g_settings.enabled || g_userHidden) return false;
    if (g_settings.visibility == VisibilityMode::DesktopLayer) return true;
    return g_desktopActive;
}

static void UpdateVisibility(bool animate) {
    bool show = ShouldShowTiles();
    bool anim = animate && g_settings.animations && g_settings.animationMs > 0;
    bool needTimer = false;
    for (auto& fp : g_folders) {
        FFolder* f = fp.get();
        if (!f->hwnd) continue;
        if (show) {
            f->alphaTarget = 255;
            if (!f->shown) {
                f->shown = true;
                f->alpha = anim ? 0 : 255;
                TilePresent(f);
                ShowWindow(f->hwnd, SW_SHOWNOACTIVATE);
            }
        } else {
            f->alphaTarget = 0;
            if (f->shown && !anim) {
                f->shown = false;
                f->alpha = 0;
                ShowWindow(f->hwnd, SW_HIDE);
            }
        }
        if (f->alpha != f->alphaTarget) needTimer = true;
    }
    if (show) PlaceTilesAboveDesktop();
    if (needTimer)
        SetTimer(g_controller, TIMER_TILE_FADE, 15, nullptr);
    else
        KillTimer(g_controller, TIMER_TILE_FADE);
}

static void TileFadeStep() {
    int step = std::max(8, 255 * 15 / std::max(60, g_settings.animationMs));
    bool more = false;
    for (auto& fp : g_folders) {
        FFolder* f = fp.get();
        if (!f->hwnd || f->alpha == f->alphaTarget) continue;
        if (f->alpha < f->alphaTarget)
            f->alpha = std::min(f->alphaTarget, f->alpha + step);
        else
            f->alpha = std::max(f->alphaTarget, f->alpha - step);
        TilePresent(f);
        if (f->alpha == 0 && f->alphaTarget == 0 && f->shown) {
            f->shown = false;
            ShowWindow(f->hwnd, SW_HIDE);
        }
        if (f->alpha != f->alphaTarget) more = true;
    }
    if (!more) KillTimer(g_controller, TIMER_TILE_FADE);
}

static bool PointInRect(const RECT& r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

static LRESULT CALLBACK TileWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FFolder* f = FolderFromHwnd(hwnd);
    if (!f) return DefWindowProcW(hwnd, msg, wp, lp);
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        // "Show desktop" in newer Windows builds minimizes every window,
        // ours included. A folder belongs on the desktop: never minimize.
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0) == SC_MINIMIZE) return 0;
            break;
        case WM_SIZE:
            if (wp == SIZE_MINIMIZED) PostMessageW(hwnd, WM_APP_UNMINIMIZE, 0, 0);
            break;
        case WM_APP_UNMINIMIZE:
            if (IsIconic(hwnd)) {
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                TileRefresh(f);
                PlaceTilesAboveDesktop();
            }
            return 0;
        case WM_WINDOWPOSCHANGING: {
            // Stay pinned directly above the desktop: refuse z-order changes
            // that we didn't make ourselves (e.g. from a click).
            auto* wpos = (WINDOWPOS*)lp;
            if (!g_allowZ && !(wpos->flags & SWP_NOZORDER)) wpos->flags |= SWP_NOZORDER;
            break;
        }
        case WM_DPICHANGED:
            TileRefresh(f);
            return 0;
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            if (!f->hover) {
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
            }
            if (f->mouse != MouseMode::None && !(wp & MK_LBUTTON)) {
                // The button-up went elsewhere (e.g. a modal loop ate it):
                // never keep dragging without the button held.
                f->mouse = MouseMode::None;
                if (GetCapture() == hwnd) ReleaseCapture();
            }
            if (f->mouse == MouseMode::Pending && !f->locked) {
                int dx = abs(x - f->downPt.x), dy = abs(y - f->downPt.y);
                if (dx > GetSystemMetrics(SM_CXDRAG) || dy > GetSystemMetrics(SM_CYDRAG)) {
                    f->mouse = f->downOnGrip ? MouseMode::Resize : MouseMode::Move;
                    FFLOG(L"Tile %d: %ls", f->id, f->mouse == MouseMode::Resize ? L"resize" : L"move");
                }
            }
            if (f->mouse == MouseMode::Move) {
                POINT pt;
                GetCursorPos(&pt);
                f->x = pt.x - f->grabOffset.x;
                f->y = pt.y - f->grabOffset.y;
                int oldDpi = f->dpi;
                RECT oldRc = f->rc;
                TileLayout(f);
                // Show the window exactly where the user drags it (no clamping
                // while dragging); clamp is applied when the drag ends.
                int w = f->rc.right - f->rc.left, h = f->rc.bottom - f->rc.top;
                f->rc = {f->x, f->y, f->x + w, f->y + h};
                if (f->dpi != oldDpi || w != oldRc.right - oldRc.left) TileRender(f);
                TilePresent(f);
                RenameFollowTile(f);
                // Over another folder's bubble? Then dropping merges into it.
                int target = 0;
                if (f->linkedPath.empty()) {
                    for (auto& other : g_folders) {
                        FFolder* o = other.get();
                        if (o == f || !o->shown || !o->linkedPath.empty()) continue;
                        RECT br = {o->rc.left + o->bubble.left, o->rc.top + o->bubble.top, o->rc.left + o->bubble.right, o->rc.top + o->bubble.bottom};
                        if (PtInRect(&br, pt)) target = o->id;
                    }
                }
                if (target != f->mergeTarget) {
                    if (FFolder* old = FindFolder(f->mergeTarget)) {
                        old->dragOver = false;
                        TileRender(old);
                        TilePresent(old);
                    }
                    if (FFolder* nt = FindFolder(target)) {
                        nt->dragOver = true;
                        TileRender(nt);
                        TilePresent(nt);
                    }
                    f->mergeTarget = target;
                    f->alpha = target ? 150 : 255;  // see-through while over a target
                    TilePresent(f);
                }
            } else if (f->mouse == MouseMode::Resize) {
                POINT pt;
                GetCursorPos(&pt);
                int bubbleLeft = f->rc.left + f->bubble.left;
                int bubbleTop = f->rc.top + f->bubble.top;
                int sizePx = std::max(pt.x - bubbleLeft, pt.y - bubbleTop);
                int dip = Clamp(MulDiv(sizePx, 96, f->dpi), 32, 256);
                if (dip != f->tileSize) {
                    // Keep the bubble's top-left corner in place.
                    int oldBubbleLeft = bubbleLeft;
                    f->tileSize = dip;
                    TileMetrics m = ComputeTileMetrics(f, f->dpi);
                    f->x = oldBubbleLeft - (m.w - m.bubble) / 2;
                    f->y = bubbleTop - m.margin;
                    TileRefresh(f);
                }
            } else {
                TileSetHover(f, true, !f->locked && PointInRect(TileGripRect(f), x, y));
            }
            if (f->hoverGrip && !f->locked) SetCursor(LoadCursorW(nullptr, IDC_SIZENWSE));
            else SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) return TRUE;  // set in WM_MOUSEMOVE
            break;
        case WM_MOUSELEAVE:
            TileSetHover(f, false, false);
            return 0;
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            f->suppressOpen = false;
            if (PanelFolder()) {
                // A click on a folder bubble while a panel is open closes it
                // (like clicking outside it).
                bool same = PanelIsOpenFor(f);
                ClosePanel(true);
                if (same) f->suppressOpen = true;
            }
            f->mouse = MouseMode::Pending;
            f->dragStart = {f->x, f->y};
            f->mergeTarget = 0;
            f->downPt = {x, y};
            f->downOnGrip = PointInRect(TileGripRect(f), x, y);
            POINT pt;
            GetCursorPos(&pt);
            f->grabOffset = {pt.x - f->rc.left, pt.y - f->rc.top};
            SetCapture(hwnd);
            return 0;
        }
        case WM_LBUTTONUP: {
            MouseMode mode = f->mouse;
            f->mouse = MouseMode::None;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (mode == MouseMode::Move && f->mergeTarget) {
                int target = f->mergeTarget;
                f->mergeTarget = 0;
                if (FFolder* t = FindFolder(target)) {
                    t->dragOver = false;
                    TileRefresh(t);
                }
                f->x = f->dragStart.x;
                f->y = f->dragStart.y;
                f->alpha = 255;
                TileRefresh(f);
                // Merge after this message: the source window goes away.
                PostMessageW(g_controller, WM_APP_MERGE, (WPARAM)f->id, (LPARAM)target);
                return 0;
            }
            if (mode == MouseMode::Move || mode == MouseMode::Resize) {
                f->x = f->rc.left;
                f->y = f->rc.top;
                TileRefresh(f);
                f->x = f->rc.left;
                f->y = f->rc.top;
                MarkDirty();
            } else if (mode == MouseMode::Pending && g_settings.openFolderSingleClick && !f->suppressOpen) {
                OpenPanel(f);
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK:
            if (!g_settings.openFolderSingleClick && !f->suppressOpen) OpenPanel(f);
            f->mouse = MouseMode::None;
            return 0;
        case WM_CAPTURECHANGED:
            if (f->mergeTarget) {
                if (FFolder* t = FindFolder(f->mergeTarget)) {
                    t->dragOver = false;
                    TileRefresh(t);
                }
                f->mergeTarget = 0;
                f->alpha = 255;
            }
            if (f->mouse == MouseMode::Move || f->mouse == MouseMode::Resize) {
                f->x = f->rc.left;
                f->y = f->rc.top;
                TileRefresh(f);
                MarkDirty();
            }
            f->mouse = MouseMode::None;
            return 0;
        case WM_RBUTTONUP: {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ClientToScreen(hwnd, &pt);
            ShowTileMenu(f, pt);
            return 0;
        }
        case WM_CONTEXTMENU:
            return 0;
        case WM_MOUSEWHEEL:
            FFLOG(L"Tile wheel delta=%d keys=0x%x", GET_WHEEL_DELTA_WPARAM(wp), GET_KEYSTATE_WPARAM(wp));
            if (((GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) || (GetKeyState(VK_CONTROL) & 0x8000)) && !f->locked) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 8 : -8;
                int bubbleLeft = f->rc.left + f->bubble.left, bubbleTop = f->rc.top + f->bubble.top;
                f->tileSize = Clamp(f->tileSize + delta, 32, 256);
                TileMetrics m = ComputeTileMetrics(f, f->dpi);
                f->x = bubbleLeft - (m.w - m.bubble) / 2;
                f->y = bubbleTop - m.margin;
                TileRefresh(f);
                MarkDirty();
                return 0;
            }
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void CreateFolderWindow(FFolder* f) {
    if (f->hwnd) return;
    TileLayout(f);
    f->hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kTileClass, f->name.c_str(), WS_POPUP, f->rc.left, f->rc.top,
                              f->rc.right - f->rc.left, f->rc.bottom - f->rc.top, nullptr, nullptr, g_module, nullptr);
    if (!f->hwnd) {
        FFLOG(L"CreateWindowEx failed (%u)", GetLastError());
        return;
    }
    f->alpha = 0;
    f->shown = false;
    TileRender(f);
    TilePresent(f);
    f->drop = new DropTarget(f->hwnd, DropKind::Tile, f->id);
    if (FAILED(RegisterDragDrop(f->hwnd, f->drop))) FFLOG(L"RegisterDragDrop failed");
}

static void DestroyFolderWindow(FFolder* f) {
    if (f->hwnd) {
        RevokeDragDrop(f->hwnd);
        DestroyWindow(f->hwnd);
        f->hwnd = nullptr;
    }
    SafeRelease(f->drop);
    f->surf.Destroy();
    f->shown = false;
}

// ---------------------------------------------------------------------------
// Folder management
// ---------------------------------------------------------------------------

static std::wstring UniqueName(const std::wstring& base) {
    auto exists = [](const std::wstring& n) {
        for (auto& f : g_folders)
            if (f->name == n) return true;
        return false;
    };
    if (!exists(base)) return base;
    for (int i = 2; i < 1000; i++) {
        std::wstring n = base + L" (" + std::to_wstring(i) + L")";
        if (!exists(n)) return n;
    }
    return base;
}

static FFolder* AddFolder(std::unique_ptr<FFolder> fp) {
    FFolder* f = fp.get();
    g_folders.push_back(std::move(fp));
    CreateFolderWindow(f);
    UpdateVisibility(true);
    MarkDirty();
    return f;
}

static FFolder* CreateNewFolderAt(POINT screenPt, const std::wstring& name) {
    auto fp = NewFolderData(UniqueName(name));
    HMONITOR mon = MonitorFromPoint(screenPt, MONITOR_DEFAULTTONEAREST);
    int dpi = MonitorDpi(mon);
    TileMetrics m = ComputeTileMetrics(fp.get(), dpi);
    fp->x = screenPt.x - m.w / 2;
    fp->y = screenPt.y - m.margin - m.bubble / 2;
    return AddFolder(std::move(fp));
}

// Returns false (and keeps the folder) if its files couldn't all be moved
// back to the desktop.
static bool DeleteFolder(FFolder* f) {
    if (PanelIsOpenFor(f)) ClosePanel(false);
    int id = f->id;
    // A folder showing a disk folder never touches that folder's files.
    if (f->linkedPath.empty() && !EmptyFolderToDesktop(f, g_controller)) {
        f = FindFolder(id);
        if (f) {
            SyncFolderWithDir(f);
            TileRefresh(f);
        }
        return false;
    }
    f = FindFolder(id);
    if (!f) return true;
    DestroyFolderWindow(f);
    for (size_t i = 0; i < g_folders.size(); i++) {
        if (g_folders[i].get() == f) {
            g_folders.erase(g_folders.begin() + i);
            break;
        }
    }
    MarkDirty();
    return true;
}

static void ApplyNewFolderSetting() {
    int created = 0;
    for (auto& name : g_settings.newFolders) {
        bool exists = false;
        for (auto& f : g_folders)
            if (f->name == name) exists = true;
        if (exists) continue;
        auto fp = NewFolderData(name);
        DefaultPosition(fp.get(), (int)g_folders.size());
        AddFolder(std::move(fp));
        created++;
    }
    if (created) FFLOG(L"Created %d folders from settings", created);
}

static void ResetEverything() {
    ClosePanel(false);
    // Never lose files: give every folder's content back to the desktop.
    for (auto& f : g_folders)
        if (f->linkedPath.empty()) EmptyFolderToDesktop(f.get(), g_controller);
    for (auto& f : g_folders) DestroyFolderWindow(f.get());
    g_folders.clear();
    g_nextId = 1;
    ClearIconCache();
    auto fp = NewFolderData(Str(S_DefaultName));
    DefaultPosition(fp.get(), 0);
    AddFolder(std::move(fp));
}

// ---------------------------------------------------------------------------
// "New > Floating folder" in the desktop's right-click menu.
// Windows 11's compact menu can't be extended by hooking, but it does list
// ShellNew types. Registering an empty ".ffolder" type puts "Floating folder"
// under New; when Explorer creates that file on the desktop we delete it and
// create a floating folder in its place.
// ---------------------------------------------------------------------------

static const wchar_t kShellNewExt[] = L"Software\\Classes\\.ffolder";
static const wchar_t kShellNewProgId[] = L"Software\\Classes\\FloatingFolders.NewFolder";
static ULONG g_shNotifyId;

static std::wstring RegString(HKEY root, const wchar_t* key, const wchar_t* value) {
    wchar_t buf[512];
    DWORD size = sizeof(buf);
    if (RegGetValueW(root, key, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, buf, &size) != ERROR_SUCCESS) return L"";
    return buf;
}

static void RegSetString(const wchar_t* key, const wchar_t* value, const std::wstring& data, DWORD type = REG_SZ) {
    RegSetKeyValueW(HKEY_CURRENT_USER, key, value, type, data.c_str(), (DWORD)((data.size() + 1) * sizeof(wchar_t)));
}

#ifdef FF_STANDALONE
static const wchar_t kDesktopVerb[] = L"Software\\Classes\\DesktopBackground\\Shell\\DeskNest";

// "New floating folder" right in the desktop's right-click menu: runs
// DeskNest.exe --new-folder, which asks the running copy to make a folder.
static void RegisterDesktopVerb() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring cmd = std::wstring(L"\"") + exe + L"\" --new-folder";
    std::wstring key = kDesktopVerb;
    if (RegString(HKEY_CURRENT_USER, (key + L"\\command").c_str(), nullptr) == cmd && RegString(HKEY_CURRENT_USER, kDesktopVerb, L"MUIVerb") == Str(S_NewFolder)) return;
    RegSetString(kDesktopVerb, L"MUIVerb", Str(S_NewFolder));
    RegSetString(kDesktopVerb, L"Icon", std::wstring(L"\"") + exe + L"\",0");
    RegSetString(kDesktopVerb, L"Position", L"Top");
    RegSetString((key + L"\\command").c_str(), nullptr, cmd);
}

static void UnregisterDesktopVerb() {
    RegDeleteTreeW(HKEY_CURRENT_USER, kDesktopVerb);
}
#endif

// Explorer caches the list of types under "New"; if the cache predates our
// type it never shows "Floating folder". Dropping the cache makes Explorer
// rebuild it the next time the menu opens.
static void RefreshNewMenuCache() {
    const wchar_t* key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Discardable\\PostSetup\\ShellNew";
    std::vector<wchar_t> buf(16384);
    DWORD size = (DWORD)(buf.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"Classes", RRF_RT_REG_MULTI_SZ, nullptr, buf.data(), &size) != ERROR_SUCCESS) return;
    for (const wchar_t* p = buf.data(); *p; p += wcslen(p) + 1)
        if (!_wcsicmp(p, L".ffolder")) return;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, key, L"Classes");
    FFLOG(L"Cleared Explorer's New-menu cache");
}

static void RegisterShellNew() {
#ifdef FF_STANDALONE
    RegisterDesktopVerb();
#endif
    RefreshNewMenuCache();
    std::wstring name = Str(S_FolderTypeName);
    bool same = RegString(HKEY_CURRENT_USER, kShellNewExt, nullptr) == L"FloatingFolders.NewFolder" &&
                RegString(HKEY_CURRENT_USER, kShellNewProgId, nullptr) == name;
    if (same) return;
    RegSetString(kShellNewExt, nullptr, L"FloatingFolders.NewFolder");
    RegSetString((std::wstring(kShellNewExt) + L"\\ShellNew").c_str(), L"NullFile", L"");
    RegSetString(kShellNewProgId, nullptr, name);
    RegSetString((std::wstring(kShellNewProgId) + L"\\DefaultIcon").c_str(), nullptr, L"%SystemRoot%\\System32\\imageres.dll,-3", REG_EXPAND_SZ);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

static void UnregisterShellNew() {
#ifdef FF_STANDALONE
    UnregisterDesktopVerb();
#endif
    if (RegString(HKEY_CURRENT_USER, kShellNewExt, nullptr).empty()) return;
    RegDeleteTreeW(HKEY_CURRENT_USER, kShellNewExt);
    RegDeleteTreeW(HKEY_CURRENT_USER, kShellNewProgId);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

static void StartDesktopWatch() {
    PIDLIST_ABSOLUTE user = nullptr, pub = nullptr;
    SHGetKnownFolderIDList(FOLDERID_Desktop, 0, nullptr, &user);
    SHGetKnownFolderIDList(FOLDERID_PublicDesktop, 0, nullptr, &pub);
    SHChangeNotifyEntry entries[2] = {};
    int n = 0;
    if (user) entries[n++] = {user, FALSE};
    if (pub) entries[n++] = {pub, FALSE};
    SHChangeNotifyEntry all[3] = {entries[0], entries[1], {}};
    PIDLIST_ABSOLUTE dataDir = nullptr;
#ifdef FF_STANDALONE
    if (!g_dataPath.empty() && SUCCEEDED(SHParseDisplayName(ParentDir(g_dataPath).c_str(), nullptr, &dataDir, 0, nullptr)) && dataDir)
        all[n++] = {dataDir, FALSE};
#endif
    if (n) g_shNotifyId = SHChangeNotifyRegister(g_controller, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery,
                                                 SHCNE_CREATE | SHCNE_RENAMEITEM | SHCNE_UPDATEITEM,
                                                 WM_APP_SHELLNOTIFY, n, all);
    CoTaskMemFree(dataDir);
    CoTaskMemFree(user);
    CoTaskMemFree(pub);
}

static void StopDesktopWatch() {
    if (g_shNotifyId) SHChangeNotifyDeregister(g_shNotifyId);
    g_shNotifyId = 0;
}

static RECT TileRenameRect(const FFolder* f);

static void NewFolderWithRename(POINT at) {
    g_desktopActive = true;
    FFolder* nf = CreateNewFolderAt(at, Str(S_NewFolderName));
    UpdateVisibility(false);
    if (nf && nf->hwnd) BeginRename(nf, TileRenameRect(nf), nf->dpi);
}

static void OnShellNotify(WPARAM wp, LPARAM lp) {
    PIDLIST_ABSOLUTE* pidls = nullptr;
    LONG event = 0;
    HANDLE lock = SHChangeNotification_Lock((HANDLE)wp, (DWORD)lp, &pidls, &event);
    if (!lock) return;
    std::wstring path;
    PCIDLIST_ABSOLUTE item = nullptr;
    if (pidls) item = (event & SHCNE_RENAMEITEM) ? pidls[1] : pidls[0];
    wchar_t buf[MAX_PATH];
    if (item && SHGetPathFromIDListW(item, buf)) path = buf;
    SHChangeNotification_Unlock(lock);
#ifdef FF_STANDALONE
    if (!path.empty() && SamePath(path, g_settingsPath)) {
        PostMessageW(g_controller, WM_APP_SETTINGS, 0, 0);
        return;
    }
#endif
    if (path.empty() || _wcsicmp(PathFindExtensionW(path.c_str()), L".ffolder") != 0) return;
    if (!FileExists(path)) return;
    FFLOG(L"New floating folder requested via %ls", path.c_str());
    DeleteFileW(path.c_str());
    POINT pt;
    GetCursorPos(&pt);
    NewFolderWithRename(pt);
}

// ---------------------------------------------------------------------------
// Rename (a small popup EDIT control)
// ---------------------------------------------------------------------------

struct RenameState {
    HWND edit = nullptr;
    HFONT font = nullptr;
    int folderId = 0;
    WNDPROC oldProc = nullptr;
    bool done = false;
    bool onTile = false;  // under a folder bubble (follows it when it moves)
};
static RenameState g_rename;

// Where the name box goes under a folder bubble (screen coordinates).
static RECT TileRenameRect(const FFolder* f) {
    RECT r = f->label;
    OffsetRect(&r, f->rc.left, f->rc.top);
    if (!g_settings.showLabels) r = {f->rc.left, f->rc.bottom, f->rc.right, f->rc.bottom + Sc(26, f->dpi)};
    r.left = std::min(r.left, f->rc.left + f->bubble.left - Sc(30, f->dpi));
    r.right = std::max(r.right, f->rc.left + f->bubble.right + Sc(30, f->dpi));
    return r;
}

// Keeps an open name box under its folder while the folder moves.
static void RenameFollowTile(const FFolder* f) {
    if (!g_rename.edit || g_rename.done || !g_rename.onTile || g_rename.folderId != f->id) return;
    RECT r = TileRenameRect(f);
    RECT cur;
    GetWindowRect(g_rename.edit, &cur);
    int h = cur.bottom - cur.top;
    int cy = (r.top + r.bottom) / 2;
    SetWindowPos(g_rename.edit, nullptr, r.left, cy - h / 2, r.right - r.left, h, SWP_NOZORDER | SWP_NOACTIVATE);
}


static void FinishRename(bool commit) {
    if (!g_rename.edit || g_rename.done) return;
    g_rename.done = true;
    if (commit) {
        int len = GetWindowTextLengthW(g_rename.edit);
        std::wstring text(len + 1, L'\0');
        GetWindowTextW(g_rename.edit, text.data(), len + 1);
        text.resize(len);
        while (!text.empty() && iswspace(text.back())) text.pop_back();
        while (!text.empty() && iswspace(text.front())) text.erase(text.begin());
        FFolder* f = FindFolder(g_rename.folderId);
        if (f && !text.empty() && text != f->name) {
            f->name = text;
            SetWindowTextW(f->hwnd, text.c_str());
            TileRefresh(f);
            PanelRefresh();
            MarkDirty();
        }
    }
    // Destroy later: we may be inside the edit's own window procedure.
    PostMessageW(g_controller, WM_APP_RENAME_DONE, 0, 0);
}

static void DestroyRenameWindow() {
    if (g_rename.edit) {
        HWND e = g_rename.edit;
        g_rename.edit = nullptr;
        DestroyWindow(e);
    }
    if (g_rename.font) {
        DeleteObject(g_rename.font);
        g_rename.font = nullptr;
    }
}

static LRESULT CALLBACK RenameEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC old = g_rename.oldProc;
    switch (msg) {
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS;
        case WM_KEYDOWN:
            if (wp == VK_RETURN) {
                FinishRename(true);
                return 0;
            }
            if (wp == VK_ESCAPE) {
                FinishRename(false);
                return 0;
            }
            break;
        case WM_CHAR:
            if (wp == VK_RETURN || wp == VK_ESCAPE) return 0;
            break;
        case WM_KILLFOCUS:
            FinishRename(true);
            break;
    }
    return CallWindowProcW(old, hwnd, msg, wp, lp);
}

static void BeginRename(FFolder* f, const RECT& screenRect, int dpi) {
    DestroyRenameWindow();
    g_rename = {};
    g_rename.folderId = f->id;
    LOGFONTW lf = {};
    lf.lfHeight = -Sc(14, dpi);
    lf.lfWeight = FW_NORMAL;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, LF_FACESIZE, L"Segoe UI");
    g_rename.font = CreateFontIndirectW(&lf);
    DWORD exStyle = WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    if (IsRtlText(f->name) || g_settings.hebrew) exStyle |= WS_EX_RTLREADING | WS_EX_RIGHT;
    int h = Sc(26, dpi);
    int cy = (screenRect.top + screenRect.bottom) / 2;
    HWND owner = PanelIsOpenFor(f) ? PanelHwnd() : g_controller;
    g_rename.onTile = !PanelIsOpenFor(f);
    g_rename.edit = CreateWindowExW(exStyle, L"EDIT", f->name.c_str(), WS_POPUP | WS_BORDER | ES_AUTOHSCROLL | ES_CENTER, screenRect.left, cy - h / 2,
                                    screenRect.right - screenRect.left, h, owner, nullptr, g_module, nullptr);
    if (!g_rename.edit) return;
    SendMessageW(g_rename.edit, WM_SETFONT, (WPARAM)g_rename.font, TRUE);
    SendMessageW(g_rename.edit, EM_SETLIMITTEXT, 120, 0);
    g_rename.oldProc = (WNDPROC)SetWindowLongPtrW(g_rename.edit, GWLP_WNDPROC, (LONG_PTR)RenameEditProc);
    ShowWindow(g_rename.edit, SW_SHOW);
    SetForegroundWindow(g_rename.edit);
    SetFocus(g_rename.edit);
    SendMessageW(g_rename.edit, EM_SETSEL, 0, -1);
}

// ---------------------------------------------------------------------------
// Panel (the open folder)
// ---------------------------------------------------------------------------

struct PanelState {
    HWND hwnd = nullptr;
    int folderId = 0;
    DropTarget* drop = nullptr;
    int dpi = 96;
    RECT monitor = {};
    RECT work = {};
    RECT rc = {};      // window rect (screen)
    RECT visual = {};  // panel rect inside the window (client coords)
    RECT tileBubble = {};  // the tile's bubble, client coords (animation origin)
    Surface frame;
    std::unique_ptr<Gdiplus::Bitmap> content;  // fully rendered panel
    // Blur source: a downscaled, blurred snapshot of the monitor.
    std::unique_ptr<Gdiplus::Bitmap> backdrop;
    int backdropScale = 1;
    // Layout.
    int headerH = 0, pad = 0, cellW = 0, cellH = 0, gap = 0, cols = 1, gridLeft = 0, contentTop = 0, iconPx = 0;
    int scroll = 0, maxScroll = 0;
    int hover = -1, selected = -1, dropIndex = -1;
    bool hoverTitle = false;
    // Mouse.
    enum class Mode { None, PendingItem, Resize } mode = Mode::None;
    POINT downPt = {};
    int downItem = -1;
    RECT resizeStart = {};
    POINT resizeOrigin = {};
    // Animation.
    bool animating = false;
    DWORD openTick = 0;  // when it opened (a double click that opened it must not launch an item)
    bool closing = false;
    DWORD animStart = 0;
};
static PanelState g_panel;

static HWND PanelHwnd() {
    return g_panel.hwnd;
}

static FFolder* PanelFolder() {
    return g_panel.hwnd ? FindFolder(g_panel.folderId) : nullptr;
}

static bool PanelIsOpenFor(const FFolder* f) {
    return g_panel.hwnd && f && g_panel.folderId == f->id;
}

static int PanelMargin(int dpi) {
    return Sc(g_settings.shadow ? 26 : 2, dpi);
}

static void PanelComputeLayout() {
    FFolder* f = PanelFolder();
    if (!f) return;
    int dpi = g_panel.dpi;
    int vw = g_panel.visual.right - g_panel.visual.left, vh = g_panel.visual.bottom - g_panel.visual.top;
    g_panel.headerH = Sc(48, dpi);
    g_panel.pad = Sc(14, dpi);
    g_panel.iconPx = Sc(g_settings.iconSize, dpi);
    g_panel.gap = Sc(g_settings.iconSpacing, dpi);
    g_panel.cellW = std::max(g_panel.iconPx + Sc(16, dpi), (int)(g_panel.iconPx * 1.55f));
    float fontPx = (float)Sc(12, dpi);
    g_panel.cellH = Sc(8, dpi) + g_panel.iconPx + Sc(6, dpi) + (int)std::ceil(fontPx * 1.36f * 2) + Sc(6, dpi);
    int contentW = vw - g_panel.pad * 2;
    g_panel.cols = std::max(1, (contentW + g_panel.gap) / (g_panel.cellW + g_panel.gap));
    int gridW = g_panel.cols * g_panel.cellW + (g_panel.cols - 1) * g_panel.gap;
    g_panel.gridLeft = g_panel.visual.left + g_panel.pad + (contentW - gridW) / 2;
    g_panel.contentTop = g_panel.visual.top + g_panel.headerH;
    int rows = ((int)f->items.size() + g_panel.cols - 1) / g_panel.cols;
    int totalH = rows * g_panel.cellH + std::max(0, rows - 1) * g_panel.gap + g_panel.pad;
    int viewH = vh - g_panel.headerH;
    g_panel.maxScroll = std::max(0, totalH - viewH);
    g_panel.scroll = Clamp(g_panel.scroll, 0, g_panel.maxScroll);
}

static RECT PanelItemRect(int i) {
    int col = i % g_panel.cols, row = i / g_panel.cols;
    if (g_settings.hebrew) col = g_panel.cols - 1 - col;
    int x = g_panel.gridLeft + col * (g_panel.cellW + g_panel.gap);
    int y = g_panel.contentTop + row * (g_panel.cellH + g_panel.gap) - g_panel.scroll;
    return {x, y, x + g_panel.cellW, y + g_panel.cellH};
}

static RECT PanelTitleRect() {
    int dpi = g_panel.dpi;
    return {g_panel.visual.left + Sc(18, dpi), g_panel.visual.top + Sc(8, dpi), g_panel.visual.right - Sc(18, dpi), g_panel.visual.top + g_panel.headerH - Sc(6, dpi)};
}

static RECT PanelGripRect() {
    int g = Sc(18, g_panel.dpi);
    return {g_panel.visual.right - g, g_panel.visual.bottom - g, g_panel.visual.right, g_panel.visual.bottom};
}

static bool PanelInContent(int x, int y) {
    return x >= g_panel.visual.left && x < g_panel.visual.right && y >= g_panel.contentTop && y < g_panel.visual.bottom;
}

// Item index under a client point (-1 if none).
static int PanelHitItem(int x, int y) {
    FFolder* f = PanelFolder();
    if (!f || !PanelInContent(x, y)) return -1;
    for (int i = 0; i < (int)f->items.size(); i++)
        if (PointInRect(PanelItemRect(i), x, y)) return i;
    return -1;
}

// Insertion index for a drop at a client point.
static int PanelInsertIndex(int x, int y) {
    FFolder* f = PanelFolder();
    if (!f) return -1;
    int n = (int)f->items.size();
    if (n == 0) return 0;
    int best = n;
    long bestDist = LONG_MAX;
    for (int i = 0; i <= n; i++) {
        // Candidate slot i: the left edge of item i (or right edge of the last).
        RECT r = PanelItemRect(std::min(i, n - 1));
        bool after = i == n;
        int sx = g_settings.hebrew ? (after ? r.left : r.right) : (after ? r.right : r.left);
        int sy = (r.top + r.bottom) / 2;
        long dx = x - sx, dy = (y - sy) * 2;
        long d = dx * dx + dy * dy;
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return best;
}

static int PanelIndexFromScreenPoint(POINT pt, bool forInsert) {
    if (!g_panel.hwnd) return -1;
    ScreenToClient(g_panel.hwnd, &pt);
    return forInsert ? PanelInsertIndex(pt.x, pt.y) : PanelHitItem(pt.x, pt.y);
}

static void CaptureBackdrop() {
    g_panel.backdrop.reset();
    if (g_settings.blurRadius <= 0) return;
    int mw = g_panel.monitor.right - g_panel.monitor.left, mh = g_panel.monitor.bottom - g_panel.monitor.top;
    if (mw <= 0 || mh <= 0) return;
    int radius = Sc(g_settings.blurRadius, g_panel.dpi);
    int scale = Clamp(radius / 6, 1, 4);
    int sw = (mw + scale - 1) / scale, sh = (mh + scale - 1) / scale;
    Surface s;
    if (!s.Ensure(sw, sh)) return;
    HDC screen = GetDC(nullptr);
    SetStretchBltMode(s.dc, HALFTONE);
    SetBrushOrgEx(s.dc, 0, 0, nullptr);
    StretchBlt(s.dc, 0, 0, sw, sh, screen, g_panel.monitor.left, g_panel.monitor.top, mw, mh, SRCCOPY | CAPTUREBLT);
    ReleaseDC(nullptr, screen);
    GdiFlush();
    for (size_t i = 0; i < (size_t)sw * sh; i++) s.bits[i] |= 0xFF000000;
    BlurPixels(s.bits, sw, sh, sw, std::max(1, radius / scale));
    g_panel.backdrop.reset(BitmapFromPixels(s.bits, sw, sh));
    g_panel.backdropScale = scale;
    s.Destroy();
}

static void PanelRenderContent() {
    FFolder* f = PanelFolder();
    if (!f) return;
    PanelComputeLayout();
    int w = g_panel.rc.right - g_panel.rc.left, h = g_panel.rc.bottom - g_panel.rc.top;
    if (!g_panel.content || (int)g_panel.content->GetWidth() != w || (int)g_panel.content->GetHeight() != h)
        g_panel.content.reset(new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB));
    Gdiplus::Graphics g(g_panel.content.get());
    SetupGraphics(g);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    int dpi = g_panel.dpi;
    Gdiplus::RectF v((float)g_panel.visual.left, (float)g_panel.visual.top, (float)(g_panel.visual.right - g_panel.visual.left),
                     (float)(g_panel.visual.bottom - g_panel.visual.top));
    float radius = (float)Sc(g_settings.cornerRadius, dpi);

    if (g_settings.shadow) DrawSoftShadow(g, v, radius, Sc(14, dpi), Scf(5, dpi), 110);

    Gdiplus::GraphicsPath path;
    AddRoundRect(path, v, radius);

    // Background: blurred snapshot + tint.
    if (g_panel.backdrop) {
        int vw = (int)v.Width, vh = (int)v.Height;
        Gdiplus::Bitmap tex(vw, vh, PixelFormat32bppPARGB);
        {
            Gdiplus::Graphics tg(&tex);
            tg.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
            tg.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            float s = (float)g_panel.backdropScale;
            float sx = (g_panel.rc.left + v.X - g_panel.monitor.left) / s;
            float sy = (g_panel.rc.top + v.Y - g_panel.monitor.top) / s;
            Gdiplus::ImageAttributes ia;
            ia.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
            tg.DrawImage(g_panel.backdrop.get(), Gdiplus::RectF(0, 0, (float)vw, (float)vh), sx, sy, vw / s, vh / s, Gdiplus::UnitPixel, &ia);
        }
        Gdiplus::TextureBrush tb(&tex);
        tb.TranslateTransform(v.X, v.Y);
        g.FillPath(&tb, &path);
        Gdiplus::SolidBrush tint(ColorA(f->hasColor ? f->color : g_settings.bgColor, f->hasColor ? std::max(110, (int)(g_settings.opacity * 2.55f)) : (int)(g_settings.opacity * 2.55f)));
        g.FillPath(&tint, &path);
    } else {
        Gdiplus::SolidBrush bg(ColorA(f->hasColor ? f->color : g_settings.bgColor, std::max(f->hasColor ? 200 : 30, (int)(g_settings.opacity * 2.55f))));
        g.FillPath(&bg, &path);
    }
    Gdiplus::Pen border(ColorA(g_settings.textColor, 50), Scf(1, dpi));
    g.DrawPath(&border, &path);

    // Header.
    RECT tr = PanelTitleRect();
    Gdiplus::RectF titleRc((float)tr.left, (float)tr.top, (float)(tr.right - tr.left), (float)(tr.bottom - tr.top));
    if (g_panel.hoverTitle) {
        Gdiplus::GraphicsPath tp;
        AddRoundRect(tp, titleRc, Scf(6, dpi));
        Gdiplus::SolidBrush hb(ColorA(g_settings.textColor, 22));
        g.FillPath(&hb, &tp);
    }
    TextOpts to;
    to.px = (float)Sc(16, dpi);
    to.bold = true;
    to.lines = 1;
    to.center = true;
    DrawText2(g, f->name, titleRc, g_settings.textColor, 255, to);

    // Items.
    g.SetClip(Gdiplus::RectF(v.X, (float)g_panel.contentTop, v.Width, v.Y + v.Height - g_panel.contentTop));
    if (f->items.empty()) {
        TextOpts eo;
        eo.px = (float)Sc(13, dpi);
        eo.lines = 3;
        Gdiplus::RectF er(v.X + g_panel.pad, (float)g_panel.contentTop + Sc(24, dpi), v.Width - g_panel.pad * 2, (float)Sc(60, dpi));
        DrawText2(g, Str(S_EmptyHint), er, g_settings.textColor, 150, eo);
    }
    for (int i = 0; i < (int)f->items.size(); i++) {
        RECT r = PanelItemRect(i);
        if (r.bottom < g_panel.contentTop || r.top > g_panel.visual.bottom) continue;
        Gdiplus::RectF cr((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top));
        if (i == g_panel.selected || i == g_panel.hover) {
            Gdiplus::GraphicsPath hp;
            AddRoundRect(hp, cr, Scf(10, dpi));
            Gdiplus::SolidBrush hb(ColorA(g_settings.textColor, i == g_panel.selected ? 48 : 24));
            g.FillPath(&hb, &hp);
        }
        const Item& it = f->items[i];
        Gdiplus::RectF ir(cr.X + (cr.Width - g_panel.iconPx) / 2, cr.Y + Sc(8, dpi), (float)g_panel.iconPx, (float)g_panel.iconPx);
        Gdiplus::Bitmap* icon = GetItemIcon(it.path, g_panel.iconPx);
        bool missing = !PathExistsOrVirtual(it.path);
        if (icon) {
            DrawBitmapFit(g, icon, ir, missing ? 0.35f : 1.0f);
        } else {
            Gdiplus::GraphicsPath pp;
            AddRoundRect(pp, ir, ir.Width / 4);
            Gdiplus::SolidBrush ph(ColorA(g_settings.textColor, 60));
            g.FillPath(&ph, &pp);
            TextOpts qo;
            qo.px = ir.Width / 2;
            qo.lines = 1;
            DrawText2(g, L"?", ir, g_settings.textColor, 200, qo);
        }
        TextOpts lo;
        lo.px = (float)Sc(12, dpi);
        lo.lines = 2;
        Gdiplus::RectF lr(cr.X + Sc(2, dpi), ir.Y + ir.Height + Sc(6, dpi), cr.Width - Sc(4, dpi), cr.Y + cr.Height - (ir.Y + ir.Height + Sc(6, dpi)));
        std::wstring label = it.name.empty() ? std::wstring(PathFindFileNameW(it.path.c_str())) : it.name;
        DrawText2(g, label, lr, g_settings.textColor, missing ? 130 : 240, lo);
    }
    // Insertion marker while dragging.
    if (g_panel.dropIndex >= 0 && !f->items.empty()) {
        int n = (int)f->items.size();
        RECT r = PanelItemRect(std::min(g_panel.dropIndex, n - 1));
        bool after = g_panel.dropIndex >= n;
        bool rtl = g_settings.hebrew;
        float x = (float)(rtl ? (after ? r.left : r.right) : (after ? r.right : r.left));
        x += (after != rtl ? 1 : -1) * g_panel.gap / 2.0f;
        Gdiplus::Pen mp(ColorA(g_settings.textColor, 220), Scf(3, dpi));
        mp.SetStartCap(Gdiplus::LineCapRound);
        mp.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&mp, x, (float)r.top + Sc(8, dpi), x, (float)r.bottom - Sc(8, dpi));
    }
    g.ResetClip();

    // Scroll indicator.
    if (g_panel.maxScroll > 0) {
        float viewH = v.Y + v.Height - g_panel.contentTop - Sc(12, dpi);
        float total = viewH + g_panel.maxScroll;
        float barH = std::max((float)Sc(24, dpi), viewH * viewH / total);
        float barY = g_panel.contentTop + (viewH - barH) * g_panel.scroll / g_panel.maxScroll;
        float barX = g_settings.hebrew ? v.X + Sc(4, dpi) : v.X + v.Width - Sc(8, dpi);
        Gdiplus::GraphicsPath sp;
        AddRoundRect(sp, Gdiplus::RectF(barX, barY, (float)Sc(4, dpi), barH), Scf(2, dpi));
        Gdiplus::SolidBrush sbr(ColorA(g_settings.textColor, 90));
        g.FillPath(&sbr, &sp);
    }

    // Resize grip.
    {
        float x2 = v.X + v.Width - Scf(7, dpi), y2 = v.Y + v.Height - Scf(7, dpi);
        Gdiplus::Pen gp(ColorA(g_settings.textColor, 110), Scf(1.5f, dpi));
        gp.SetStartCap(Gdiplus::LineCapRound);
        gp.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&gp, x2 - Scf(9, dpi), y2, x2, y2 - Scf(9, dpi));
        g.DrawLine(&gp, x2 - Scf(4, dpi), y2, x2, y2 - Scf(4, dpi));
    }
}

static float EaseOutCubic(float t) {
    t = 1 - t;
    return 1 - t * t * t;
}

// Composes the frame: either the plain content, or (during the open/close
// animation) the content scaled from the folder bubble.
static void PanelPresent() {
    if (!g_panel.hwnd || !g_panel.content) return;
    int w = g_panel.rc.right - g_panel.rc.left, h = g_panel.rc.bottom - g_panel.rc.top;
    if (!g_panel.frame.Ensure(w, h)) return;
    float p = 1.0f;
    if (g_panel.animating) {
        int dur = std::max(1, g_settings.animationMs);
        float t = std::min(1.0f, (GetTickCount() - g_panel.animStart) / (float)dur);
        p = g_panel.closing ? 1 - EaseOutCubic(t) : EaseOutCubic(t);
    }
    memset(g_panel.frame.bits, 0, (size_t)w * h * 4);
    {
        Gdiplus::Bitmap canvas(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)g_panel.frame.bits);
        Gdiplus::Graphics g(&canvas);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        if (p >= 0.999f) {
            g.DrawImage(g_panel.content.get(), 0, 0, w, h);
        } else {
            // Interpolate from the bubble rect to the full window rect.
            RECT b = g_panel.tileBubble;
            float bw = (float)(b.right - b.left), bh = (float)(b.bottom - b.top);
            // Start rect: the bubble scaled up so the visual panel matches it.
            float vw = (float)(g_panel.visual.right - g_panel.visual.left), vh = (float)(g_panel.visual.bottom - g_panel.visual.top);
            float sx0 = bw / vw, sy0 = bh / vh;
            float s0 = std::max(sx0, sy0);
            float startW = w * s0, startH = h * s0;
            float bcx = b.left + bw / 2, bcy = b.top + bh / 2;
            Gdiplus::RectF start(bcx - startW / 2, bcy - startH / 2, startW, startH);
            Gdiplus::RectF dst(start.X + (0 - start.X) * p, start.Y + (0 - start.Y) * p, start.Width + (w - start.Width) * p, start.Height + (h - start.Height) * p);
            g.DrawImage(g_panel.content.get(), dst);
        }
    }
    Present(g_panel.hwnd, g_panel.frame, g_panel.rc, (int)(255 * std::min(1.0f, p * 1.4f)));
}

static void PanelRefresh() {
    if (!g_panel.hwnd || g_panel.closing) return;
    FFolder* f = PanelFolder();
    if (!f) return;
    if (g_panel.selected >= (int)f->items.size()) g_panel.selected = -1;
    if (g_panel.hover >= (int)f->items.size()) g_panel.hover = -1;
    PanelRenderContent();
    PanelPresent();
}

static void PanelSetDropIndex(int index) {
    if (g_panel.dropIndex == index) return;
    g_panel.dropIndex = index;
    PanelRefresh();
}

static void PanelDestroy() {
    KillTimer(g_controller, TIMER_PANEL_ANIM);
    if (g_panel.hwnd) {
        RevokeDragDrop(g_panel.hwnd);
        HWND h = g_panel.hwnd;
        g_panel.hwnd = nullptr;
        DestroyWindow(h);
    }
    SafeRelease(g_panel.drop);
    g_panel.frame.Destroy();
    g_panel.content.reset();
    g_panel.backdrop.reset();
    g_panel.folderId = 0;
    g_panel.animating = false;
    g_panel.closing = false;
}

static void ClosePanel(bool animate) {
    if (!g_panel.hwnd) return;
    if (g_rename.edit) FinishRename(true);
    if (animate && g_settings.animations && g_settings.animationMs > 0 && !g_quitting) {
        if (g_panel.closing) return;
        g_panel.closing = true;
        g_panel.animating = true;
        g_panel.animStart = GetTickCount();
        SetTimer(g_controller, TIMER_PANEL_ANIM, 10, nullptr);
        return;
    }
    PanelDestroy();
}

// Computes where the panel goes for folder `f`.
static void PanelComputeGeometry(FFolder* f) {
    POINT c = {f->rc.left + (f->bubble.left + f->bubble.right) / 2, f->rc.top + (f->bubble.top + f->bubble.bottom) / 2};
    HMONITOR mon = MonitorFromPoint(c, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    g_panel.monitor = mi.rcMonitor;
    g_panel.work = mi.rcWork;
    g_panel.dpi = MonitorDpi(mon);
    int dpi = g_panel.dpi;
    int edge = Sc(8, dpi);
    int maxW = (mi.rcWork.right - mi.rcWork.left) - edge * 2;
    int maxH = (mi.rcWork.bottom - mi.rcWork.top) - edge * 2;
    int vw = std::min(Sc(f->panelW, dpi), maxW);
    int vh = std::min(Sc(f->panelH, dpi), maxH);
    if (f->panelAuto) {
        // Tall enough for every item and its name (same metrics as the layout).
        int pad = Sc(14, dpi), gap = Sc(g_settings.iconSpacing, dpi), iconPx = Sc(g_settings.iconSize, dpi);
        int cellW = std::max(iconPx + Sc(16, dpi), (int)(iconPx * 1.55f));
        int cellH = Sc(8, dpi) + iconPx + Sc(6, dpi) + (int)std::ceil(Sc(12, dpi) * 1.36f * 2) + Sc(6, dpi);
        int cols = std::max(1, (vw - pad * 2 + gap) / (cellW + gap));
        int rows = std::max(1, ((int)f->items.size() + cols - 1) / cols);
        int want = Sc(48, dpi) + rows * cellH + (rows - 1) * gap + pad * 2;
        if (f->items.empty()) want = Sc(48, dpi) + Sc(120, dpi);
        vh = Clamp(want, Sc(160, dpi), maxH * 4 / 5);
    }
    // Below the bubble if it fits, otherwise above, otherwise centered on it.
    int bubbleTop = f->rc.top + f->bubble.top, bubbleBottom = f->rc.top + f->bubble.bottom;
    int vx = c.x - vw / 2;
    int vy;
    if (bubbleBottom + Sc(10, dpi) + vh <= mi.rcWork.bottom - edge)
        vy = bubbleBottom + Sc(10, dpi);
    else if (bubbleTop - Sc(10, dpi) - vh >= mi.rcWork.top + edge)
        vy = bubbleTop - Sc(10, dpi) - vh;
    else
        vy = c.y - vh / 2;
    vx = Clamp(vx, mi.rcWork.left + edge, mi.rcWork.right - edge - vw);
    vy = Clamp(vy, mi.rcWork.top + edge, mi.rcWork.bottom - edge - vh);
    int m = PanelMargin(dpi);
    g_panel.rc = {vx - m, vy - m, vx + vw + m, vy + vh + m};
    g_panel.visual = {m, m, m + vw, m + vh};
    g_panel.tileBubble = {f->rc.left + f->bubble.left - g_panel.rc.left, f->rc.top + f->bubble.top - g_panel.rc.top, f->rc.left + f->bubble.right - g_panel.rc.left,
                          f->rc.top + f->bubble.bottom - g_panel.rc.top};
}

static void OpenPanel(FFolder* f) {
    if (g_quitting) return;
    if (SyncFolderWithDir(f)) TileRefresh(f);
    if (g_panel.hwnd) PanelDestroy();
    g_panel.folderId = f->id;
    g_panel.scroll = 0;
    g_panel.hover = g_panel.selected = g_panel.dropIndex = -1;
    g_panel.hoverTitle = false;
    g_panel.mode = PanelState::Mode::None;
    g_panel.openTick = GetTickCount();
    PanelComputeGeometry(f);
    CaptureBackdrop();  // before the panel is visible
    g_panel.hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | (g_overlay ? WS_EX_TOPMOST : 0), kPanelClass, f->name.c_str(), WS_POPUP,
                                   g_panel.rc.left, g_panel.rc.top, g_panel.rc.right - g_panel.rc.left, g_panel.rc.bottom - g_panel.rc.top, nullptr, nullptr,
                                   g_module, nullptr);
    if (!g_panel.hwnd) {
        FFLOG(L"Panel CreateWindowEx failed (%u)", GetLastError());
        g_panel.folderId = 0;
        return;
    }
    g_panel.drop = new DropTarget(g_panel.hwnd, DropKind::Panel, f->id);
    RegisterDragDrop(g_panel.hwnd, g_panel.drop);
    bool anim = g_settings.animations && g_settings.animationMs > 0;
    g_panel.animating = anim;
    g_panel.closing = false;
    g_panel.animStart = GetTickCount();
    PanelRenderContent();
    PanelPresent();
    ShowWindow(g_panel.hwnd, SW_SHOW);
    SetForegroundWindow(g_panel.hwnd);
    SetFocus(g_panel.hwnd);
    if (anim) SetTimer(g_controller, TIMER_PANEL_ANIM, 10, nullptr);
}

static void PanelAnimStep() {
    if (!g_panel.hwnd) {
        KillTimer(g_controller, TIMER_PANEL_ANIM);
        return;
    }
    bool done = GetTickCount() - g_panel.animStart >= (DWORD)std::max(1, g_settings.animationMs);
    if (done) {
        KillTimer(g_controller, TIMER_PANEL_ANIM);
        g_panel.animating = false;
        if (g_panel.closing) {
            PanelDestroy();
            return;
        }
    }
    PanelPresent();
}

static void LaunchPanelItem(int index, const wchar_t* verb) {
    FFolder* f = PanelFolder();
    if (!f || index < 0 || index >= (int)f->items.size()) return;
    std::wstring path = f->items[index].path;
    int folderId = f->id;
    if (LaunchPath(path, verb, g_panel.hwnd)) {
        if (g_settings.closeAfterLaunch) ClosePanel(true);
        return;
    }
    f = FindFolder(folderId);
    if (f) AskRemoveMissing(f, path, g_panel.hwnd);
}

// Takes an item out of the folder: a real file goes back to the desktop, a
// plain reference (older versions) is just dropped from the list.
static void RemoveItem(FFolder* f, int index) {
    if (!f || index < 0 || index >= (int)f->items.size()) return;
    std::wstring path = f->items[index].path;
    int id = f->id;
    if (IsInDir(path, FolderDir(f)) && FileExists(path)) {
        ShellFileOp(g_panel.hwnd ? g_panel.hwnd : g_controller, {path}, ShellOp::Move, g_desktopDir);
        f = FindFolder(id);
        if (!f) return;
        SyncFolderWithDir(f);
    } else {
        f->items.erase(f->items.begin() + index);
        MarkDirty();
    }
    TileRefresh(f);
    PanelRefresh();
}

static void DeleteItemFile(FFolder* f, int index) {
    if (!f || index < 0 || index >= (int)f->items.size()) return;
    std::wstring path = f->items[index].path;
    int id = f->id;
    ShellFileOp(g_panel.hwnd ? g_panel.hwnd : g_controller, {path}, ShellOp::Delete, L"");
    f = FindFolder(id);
    if (!f) return;
    SyncFolderWithDir(f);
    TileRefresh(f);
    PanelRefresh();
}

static void PanelBeginRename() {
    FFolder* f = PanelFolder();
    if (!f) return;
    RECT tr = PanelTitleRect();
    OffsetRect(&tr, g_panel.rc.left, g_panel.rc.top);
    BeginRename(f, tr, g_panel.dpi);
}

enum MenuId {
    CMD_OPEN = 1, CMD_RENAME, CMD_CHANGE_ICON, CMD_CHOOSE_IMAGE, CMD_RESET_ICON, CMD_SIZE_S, CMD_SIZE_M, CMD_SIZE_L, CMD_SIZE_XL, CMD_LOCK, CMD_ADD_FILES,
    CMD_ADD_FOLDER, CMD_DUPLICATE, CMD_DELETE, CMD_NEW_FOLDER, CMD_RUNAS, CMD_LOCATION, CMD_REMOVE, CMD_PROPERTIES, CMD_SORT, CMD_CLOSE, CMD_EXIT_TEST, CMD_DELETE_ITEM, CMD_SETTINGS, CMD_TOGGLE_SHOW, CMD_CHECK_UPDATES, CMD_ABOUT,
};

static UINT MenuFlags() {
    return TPM_RETURNCMD | TPM_RIGHTBUTTON | (g_settings.hebrew ? TPM_LAYOUTRTL : 0);
}

static int RunMenu(HMENU menu, POINT pt, HWND owner) {
    ModalScope modal;
    SetForegroundWindow(owner);
    int cmd = TrackPopupMenuEx(menu, MenuFlags(), pt.x, pt.y, owner, nullptr);
    PostMessageW(owner, WM_NULL, 0, 0);
    return cmd;
}

static void AddFolderItemsViaDialog(FFolder* f, HWND owner, bool folders) {
    int id = f->id;
    std::vector<Item> items = PickItems(owner, folders);
    f = FindFolder(id);
    if (!f || items.empty()) return;
    auto op = std::make_unique<PendingOp>();
    op->folderId = id;
    for (auto& it : items) {
        bool fromDesktop = IsDesktopDir(ParentDir(it.path));
        OpItem oi = OpItemFromPath(it.path, fromDesktop ? FileOpKind::Move : FileOpKind::Link);
        if (oi.pidl) op->items.push_back(std::move(oi));
    }
    RunPendingOp(*op, owner);
}

static void SortItems(FFolder* f) {
    std::stable_sort(f->items.begin(), f->items.end(), [](const Item& a, const Item& b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS, a.name.c_str(), -1, b.name.c_str(), -1, nullptr, nullptr, 0) ==
               CSTR_LESS_THAN;
    });
    MarkDirty();
    TileRefresh(f);
    PanelRefresh();
}

static void ShowItemMenu(int index, POINT pt) {
    FFolder* f = PanelFolder();
    if (!f || index < 0 || index >= (int)f->items.size()) return;
    std::wstring path = f->items[index].path;
    bool isFile = path.size() > 2 && (path[1] == L':' || (path[0] == L'\\' && path[1] == L'\\'));
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, CMD_OPEN, Str(S_Open));
    SetMenuDefaultItem(m, CMD_OPEN, FALSE);
    AppendMenuW(m, MF_STRING, CMD_RUNAS, Str(S_RunAdmin));
    AppendMenuW(m, MF_STRING | (isFile ? 0 : MF_GRAYED), CMD_LOCATION, Str(S_OpenLocation));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    bool inDir = IsInDir(path, FolderDir(f));
    AppendMenuW(m, MF_STRING, CMD_REMOVE, Str(inDir ? S_MoveToDesktop : S_Remove));
    if (inDir) AppendMenuW(m, MF_STRING, CMD_DELETE_ITEM, Str(S_DeleteItem));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | (isFile ? 0 : MF_GRAYED), CMD_PROPERTIES, Str(S_Properties));
    int folderId = f->id;
    int cmd = RunMenu(m, pt, g_panel.hwnd);
    DestroyMenu(m);
    f = FindFolder(folderId);
    if (!f || g_quitting || !PanelIsOpenFor(f)) return;
    // Re-resolve the index: the list may have changed while the menu was open.
    index = -1;
    for (size_t i = 0; i < f->items.size(); i++)
        if (f->items[i].path == path) index = (int)i;
    if (index < 0) return;
    switch (cmd) {
        case CMD_OPEN: LaunchPanelItem(index, nullptr); break;
        case CMD_RUNAS: LaunchPanelItem(index, L"runas"); break;
        case CMD_LOCATION:
            OpenFileLocation(path);
            if (g_settings.closeAfterLaunch) ClosePanel(true);
            break;
        case CMD_REMOVE: RemoveItem(f, index); break;
        case CMD_DELETE_ITEM: DeleteItemFile(f, index); break;
        case CMD_PROPERTIES: SHObjectProperties(g_panel.hwnd, SHOP_FILEPATH, path.c_str(), nullptr); break;
    }
}

static void ShowPanelMenu(POINT pt) {
    FFolder* f = PanelFolder();
    if (!f) return;
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, CMD_ADD_FILES, Str(S_AddFiles));
    AppendMenuW(m, MF_STRING, CMD_ADD_FOLDER, Str(S_AddFolder));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, CMD_RENAME, Str(S_Rename));
    AppendMenuW(m, MF_STRING | (f->items.size() > 1 ? 0 : MF_GRAYED), CMD_SORT, Str(S_SortByName));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, CMD_CLOSE, Str(S_Close));
    int folderId = f->id;
    int cmd = RunMenu(m, pt, g_panel.hwnd);
    DestroyMenu(m);
    f = FindFolder(folderId);
    if (!f || g_quitting || !PanelIsOpenFor(f)) return;
    switch (cmd) {
        case CMD_ADD_FILES: AddFolderItemsViaDialog(f, g_panel.hwnd, false); break;
        case CMD_ADD_FOLDER: AddFolderItemsViaDialog(f, g_panel.hwnd, true); break;
        case CMD_RENAME: PanelBeginRename(); break;
        case CMD_SORT: SortItems(f); break;
        case CMD_CLOSE: ClosePanel(true); break;
    }
}

static void PanelEnsureVisible(int index) {
    RECT r = PanelItemRect(index);
    if (r.top < g_panel.contentTop)
        g_panel.scroll -= g_panel.contentTop - r.top;
    else if (r.bottom > g_panel.visual.bottom - g_panel.pad)
        g_panel.scroll += r.bottom - (g_panel.visual.bottom - g_panel.pad);
}

static LRESULT CALLBACK PanelWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (hwnd != g_panel.hwnd) return DefWindowProcW(hwnd, msg, wp, lp);
    FFolder* f = PanelFolder();
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                HWND other = (HWND)lp;
                // Close when anything outside this mod gets activated. Our own
                // menus, dialogs and the rename box don't count.
                if (!IsOurWindow(other)) PostMessageW(g_controller, WM_APP_CHECKFG, 0, 0);
            }
            break;
        case WM_DPICHANGED:
            ClosePanel(false);
            return 0;
        case WM_MOUSEMOVE: {
            if (!f || g_panel.animating) return 0;
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            if (g_panel.mode != PanelState::Mode::None && !(wp & MK_LBUTTON)) {
                g_panel.mode = PanelState::Mode::None;
                if (GetCapture() == hwnd) ReleaseCapture();
            }
            if (g_panel.mode == PanelState::Mode::PendingItem) {
                if (abs(x - g_panel.downPt.x) > GetSystemMetrics(SM_CXDRAG) || abs(y - g_panel.downPt.y) > GetSystemMetrics(SM_CYDRAG)) {
                    g_panel.mode = PanelState::Mode::None;
                    if (GetCapture() == hwnd) ReleaseCapture();
                    StartItemDrag(f, g_panel.downItem, g_panel.iconPx);
                    PanelSetDropIndex(-1);
                }
                return 0;
            }
            if (g_panel.mode == PanelState::Mode::Resize) {
                POINT pt;
                GetCursorPos(&pt);
                int dpi = g_panel.dpi;
                int vw = (g_panel.resizeStart.right - g_panel.resizeStart.left) + (pt.x - g_panel.resizeOrigin.x);
                int vh = (g_panel.resizeStart.bottom - g_panel.resizeStart.top) + (pt.y - g_panel.resizeOrigin.y);
                int m = PanelMargin(dpi);
                int vx = g_panel.rc.left + m, vy = g_panel.rc.top + m;
                vw = Clamp(vw, Sc(200, dpi), g_panel.work.right - vx - Sc(4, dpi));
                vh = Clamp(vh, Sc(160, dpi), g_panel.work.bottom - vy - Sc(4, dpi));
                f->panelW = MulDiv(vw, 96, dpi);
                f->panelH = MulDiv(vh, 96, dpi);
                f->panelAuto = false;
                g_panel.rc.right = g_panel.rc.left + vw + 2 * m;
                g_panel.rc.bottom = g_panel.rc.top + vh + 2 * m;
                g_panel.visual = {m, m, m + vw, m + vh};
                PanelRefresh();
                return 0;
            }
            int hover = PanelHitItem(x, y);
            RECT tr = PanelTitleRect();
            bool hoverTitle = PointInRect(tr, x, y);
            if (hover != g_panel.hover || hoverTitle != g_panel.hoverTitle) {
                g_panel.hover = hover;
                g_panel.hoverTitle = hoverTitle;
                PanelRefresh();
            }
            SetCursor(LoadCursorW(nullptr, PointInRect(PanelGripRect(), x, y) ? IDC_SIZENWSE : (hoverTitle ? IDC_IBEAM : IDC_ARROW)));
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) return TRUE;
            break;
        case WM_MOUSELEAVE:
            if (g_panel.hover != -1 || g_panel.hoverTitle) {
                g_panel.hover = -1;
                g_panel.hoverTitle = false;
                PanelRefresh();
            }
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            if (!f || g_panel.animating) return 0;
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            if (!PointInRect(g_panel.visual, x, y)) {
                // Click in the shadow margin: treat as outside.
                ClosePanel(true);
                return 0;
            }
            if (PointInRect(PanelGripRect(), x, y)) {
                g_panel.mode = PanelState::Mode::Resize;
                g_panel.resizeStart = {g_panel.rc.left + g_panel.visual.left, g_panel.rc.top + g_panel.visual.top, g_panel.rc.left + g_panel.visual.right,
                                       g_panel.rc.top + g_panel.visual.bottom};
                GetCursorPos(&g_panel.resizeOrigin);
                SetCapture(hwnd);
                return 0;
            }
            if (PointInRect(PanelTitleRect(), x, y)) {
                PanelBeginRename();
                return 0;
            }
            int item = PanelHitItem(x, y);
            // The second click of the double click that opened the folder lands
            // on whatever item is under the cursor: don't launch it.
            if (GetTickCount() - g_panel.openTick < GetDoubleClickTime() + 150) {
                g_panel.selected = item;
                PanelRefresh();
                return 0;
            }
            if (msg == WM_LBUTTONDBLCLK && item >= 0 && !g_settings.launchItemSingleClick) {
                LaunchPanelItem(item, nullptr);
                return 0;
            }
            g_panel.selected = item;
            PanelRefresh();
            if (item >= 0) {
                g_panel.mode = PanelState::Mode::PendingItem;
                g_panel.downPt = {x, y};
                g_panel.downItem = item;
                SetCapture(hwnd);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            PanelState::Mode mode = g_panel.mode;
            g_panel.mode = PanelState::Mode::None;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (mode == PanelState::Mode::Resize) {
                MarkDirty();
            } else if (mode == PanelState::Mode::PendingItem && g_settings.launchItemSingleClick) {
                LaunchPanelItem(g_panel.downItem, nullptr);
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (g_panel.mode == PanelState::Mode::Resize) MarkDirty();
            g_panel.mode = PanelState::Mode::None;
            return 0;
        case WM_RBUTTONUP: {
            if (!f || g_panel.animating) return 0;
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            POINT pt = {x, y};
            ClientToScreen(hwnd, &pt);
            int item = PanelHitItem(x, y);
            if (item >= 0) {
                g_panel.selected = item;
                PanelRefresh();
                ShowItemMenu(item, pt);
            } else if (PointInRect(g_panel.visual, x, y)) {
                ShowPanelMenu(pt);
            }
            return 0;
        }
        case WM_CONTEXTMENU:
            return 0;
        case WM_MOUSEWHEEL: {
            if (!f) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            g_panel.scroll -= delta * Sc(60, g_panel.dpi) / WHEEL_DELTA;
            PanelRefresh();
            return 0;
        }
        case WM_KEYDOWN: {
            if (!f) return 0;
            int n = (int)f->items.size();
            int sel = g_panel.selected;
            int cols = g_panel.cols;
            bool rtl = g_settings.hebrew;
            switch (wp) {
                case VK_ESCAPE: ClosePanel(true); return 0;
                case VK_RETURN:
                    if (sel >= 0) LaunchPanelItem(sel, nullptr);
                    return 0;
                case VK_DELETE:
                    if (sel >= 0) RemoveItem(f, sel);
                    return 0;
                case VK_F2: PanelBeginRename(); return 0;
                case VK_LEFT: sel = sel < 0 ? 0 : sel + (rtl ? 1 : -1); break;
                case VK_RIGHT: sel = sel < 0 ? 0 : sel + (rtl ? -1 : 1); break;
                case VK_UP: sel = sel < 0 ? 0 : sel - cols; break;
                case VK_DOWN: sel = sel < 0 ? 0 : sel + cols; break;
                case VK_HOME: sel = 0; break;
                case VK_END: sel = n - 1; break;
                default: return 0;
            }
            if (n > 0) {
                g_panel.selected = Clamp(sel, 0, n - 1);
                PanelComputeLayout();
                PanelEnsureVisible(g_panel.selected);
                PanelRefresh();
            }
            return 0;
        }
        case WM_CLOSE:
            ClosePanel(true);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Tile context menu
// ---------------------------------------------------------------------------

static void SetTileSize(FFolder* f, int dip) {
    int bubbleLeft = f->rc.left + f->bubble.left, bubbleTop = f->rc.top + f->bubble.top;
    f->tileSize = dip;
    TileMetrics m = ComputeTileMetrics(f, f->dpi);
    f->x = bubbleLeft - (m.w - m.bubble) / 2;
    f->y = bubbleTop - m.margin;
    TileRefresh(f);
    MarkDirty();
}

// The folder's menu. Command ids are offset by `base` so several folders'
// menus can live in one menu (the tray icon's).

// ---------------------------------------------------------------------------
// Disk folders, merging, shapes and colours (menu helpers)
// ---------------------------------------------------------------------------

static const wchar_t* Tr(const wchar_t* en, const wchar_t* he) {
    return g_settings.hebrew ? he : en;
}

enum : int {
    CMD_SHAPE_DEFAULT = 60, CMD_SHAPE_ROUNDED, CMD_SHAPE_CIRCLE, CMD_SHAPE_NONE,
    CMD_COLOR_DEFAULT = 70,  // + 1..9 = kPalette
    CMD_LINK = 90, CMD_UNLINK, CMD_NEW_LINKED,
};

static bool PickFolderPath(HWND owner, std::wstring* out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(kCLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, kIID_IFileOpenDialog, (void**)&dlg))) return false;
    FILEOPENDIALOGOPTIONS opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    HRESULT hr;
    {
        ModalScope modal;
        hr = dlg->Show(owner);
    }
    bool ok = false;
    if (SUCCEEDED(hr) && !g_quitting) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(dlg->GetResult(&si))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                *out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            si->Release();
        }
    }
    dlg->Release();
    return ok;
}

// Makes `f` show a disk folder. Only for folders without files of their own.
static void LinkFolder(FFolder* f, const std::wstring& path) {
    std::wstring own = g_storeRoot + L"\\" + std::to_wstring(f->id);
    RemoveDirectoryW(own.c_str());  // only if empty
    f->linkedPath = path;
    f->items.clear();
    std::wstring display = DisplayNameOf(path);
    if (f->name == Str(S_DefaultName) || f->name == Str(S_NewFolderName) || f->name.rfind(Str(S_NewFolderName), 0) == 0) f->name = display;
    if (f->hwnd) SetWindowTextW(f->hwnd, f->name.c_str());
    SyncFolderWithDir(f);
    TileRefresh(f);
    MarkDirty();
}

static void UnlinkFolder(FFolder* f) {
    f->linkedPath.clear();
    f->items.clear();
    SyncFolderWithDir(f);
    TileRefresh(f);
    MarkDirty();
}

static void NewLinkedFolderAt(POINT at, HWND owner) {
    std::wstring path;
    if (!PickFolderPath(owner, &path)) return;
    g_userHidden = false;
    FFolder* nf = CreateNewFolderAt(at, DisplayNameOf(path));
    if (nf) LinkFolder(nf, path);
    UpdateVisibility(false);
}

// Drops `srcId` onto `dstId`: everything in src moves into dst, src goes away.
static void MergeFolders(int srcId, int dstId) {
    FFolder* src = FindFolder(srcId);
    FFolder* dst = FindFolder(dstId);
    if (!src || !dst || src == dst || !src->linkedPath.empty() || !dst->linkedPath.empty()) return;
    if (PanelFolder()) ClosePanel(false);
    if (!EnsureFolderDir(dst)) return;
    std::vector<Item> refs;
    for (auto& it : src->items)
        if (!IsInDir(it.path, FolderDir(src))) refs.push_back(it);
    std::vector<std::wstring> files = ListDir(FolderDir(src));
    if (!files.empty()) ShellFileOp(g_controller, files, ShellOp::Move, FolderDir(dst));
    src = FindFolder(srcId);
    dst = FindFolder(dstId);
    if (!src || !dst) return;
    InsertItems(dst, std::move(refs), -1);
    SyncFolderWithDir(dst);
    if (ListDir(FolderDir(src)).empty()) {
        src->items.clear();
        DeleteFolder(src);
    } else {
        SyncFolderWithDir(src);  // some files couldn't move: keep both
        TileRefresh(src);
    }
    TileRefresh(dst);
    MarkDirty();
}

static HBITMAP g_swatches[10];

static HBITMAP Swatch(int index, COLORREF c) {
    if (g_swatches[index]) return g_swatches[index];
    int px = GetSystemMetrics(SM_CYMENUCHECK);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = px;
    bi.bmiHeader.biHeight = -px;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP hb = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hb) return nullptr;
    memset(bits, 0, (size_t)px * px * 4);
    {
        Gdiplus::Bitmap canvas(px, px, px * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        Gdiplus::Graphics g(&canvas);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush br(ColorA(c, 255));
        g.FillEllipse(&br, 1.0f, 1.0f, px - 2.0f, px - 2.0f);
    }
    g_swatches[index] = hb;
    return hb;
}

static void FreeSwatches() {
    for (auto& h : g_swatches)
        if (h) {
            DeleteObject(h);
            h = nullptr;
        }
}

static const wchar_t* ColorName(int i) {
    static const wchar_t* const en[] = {L"Red", L"Orange", L"Yellow", L"Green", L"Teal", L"Blue", L"Purple", L"Pink", L"Gray"};
    static const wchar_t* const he[] = {L"אדום", L"כתום", L"צהוב", L"ירוק", L"טורקיז", L"כחול", L"סגול", L"ורוד", L"אפור"};
    return g_settings.hebrew ? he[i] : en[i];
}

static void AppendLookMenus(HMENU m, FFolder* f, UINT base) {
    HMENU shape = CreatePopupMenu();
    struct {
        UINT id;
        const wchar_t* value;
        const wchar_t* en;
        const wchar_t* he;
    } shapes[] = {{CMD_SHAPE_DEFAULT, L"", L"Default", L"ברירת מחדל"},
                  {CMD_SHAPE_ROUNDED, L"rounded", L"Rounded square", L"ריבוע מעוגל"},
                  {CMD_SHAPE_CIRCLE, L"circle", L"Circle", L"עיגול"},
                  {CMD_SHAPE_NONE, L"none", L"No background", L"בלי רקע"}};
    for (auto& sh : shapes) AppendMenuW(shape, MF_STRING | (f->shape == sh.value ? MF_CHECKED : 0), base + sh.id, Tr(sh.en, sh.he));
    AppendMenuW(m, MF_POPUP, (UINT_PTR)shape, Tr(L"Shape", L"צורה"));

    HMENU color = CreatePopupMenu();
    AppendMenuW(color, MF_STRING | (!f->hasColor ? MF_CHECKED : 0), base + CMD_COLOR_DEFAULT, Tr(L"Default", L"ברירת מחדל"));
    for (int i = 0; i < 9; i++) {
        AppendMenuW(color, MF_STRING | (f->hasColor && f->color == kPalette[i] ? MF_CHECKED : 0), base + CMD_COLOR_DEFAULT + 1 + i, ColorName(i));
        MENUITEMINFOW mii = {sizeof(mii)};
        mii.fMask = MIIM_BITMAP;
        mii.hbmpItem = Swatch(i, kPalette[i]);
        SetMenuItemInfoW(color, base + CMD_COLOR_DEFAULT + 1 + i, FALSE, &mii);
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)color, Tr(L"Color", L"צבע"));

    if (f->linkedPath.empty()) {
        bool hasOwnFiles = false;
        for (auto& it : f->items)
            if (IsInDir(it.path, FolderDir(f))) hasOwnFiles = true;
        AppendMenuW(m, MF_STRING | (hasOwnFiles ? MF_GRAYED : 0), base + CMD_LINK, Tr(L"Show a disk folder…", L"הצג תיקייה מהמחשב…"));
    } else {
        AppendMenuW(m, MF_STRING, base + CMD_UNLINK, Tr(L"Stop showing the disk folder", L"הפסק להציג את התיקייה מהמחשב"));
    }
}

// Handles the commands above; returns false if `cmd` isn't one of them.
static bool RunLookCommand(FFolder* f, int cmd, HWND owner) {
    if (cmd >= CMD_SHAPE_DEFAULT && cmd <= CMD_SHAPE_NONE) {
        static const wchar_t* const values[] = {L"", L"rounded", L"circle", L"none"};
        f->shape = values[cmd - CMD_SHAPE_DEFAULT];
        TileRefresh(f);
        MarkDirty();
        return true;
    }
    if (cmd >= CMD_COLOR_DEFAULT && cmd <= CMD_COLOR_DEFAULT + 9) {
        f->hasColor = cmd != CMD_COLOR_DEFAULT;
        if (f->hasColor) f->color = kPalette[cmd - CMD_COLOR_DEFAULT - 1];
        TileRefresh(f);
        MarkDirty();
        return true;
    }
    if (cmd == CMD_LINK) {
        int id = f->id;
        std::wstring path;
        if (PickFolderPath(owner, &path) && (f = FindFolder(id))) LinkFolder(f, path);
        return true;
    }
    if (cmd == CMD_UNLINK) {
        UnlinkFolder(f);
        return true;
    }
    if (cmd == CMD_NEW_LINKED) {
        POINT at = {f->rc.right + Sc(40, f->dpi), (f->rc.top + f->rc.bottom) / 2};
        NewLinkedFolderAt(at, owner);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Hotkey: all folders above every window, over a dimmed screen
// ---------------------------------------------------------------------------

static bool ParseHotkey(const std::wstring& text, UINT* mods, UINT* vk) {
    *mods = 0;
    *vk = 0;
    std::wstring token;
    auto flush = [&](const std::wstring& t) {
        std::wstring k;
        for (wchar_t c : t)
            if (c != L' ') k += (wchar_t)towlower(c);
        if (k.empty()) return;
        if (k == L"ctrl" || k == L"control") *mods |= MOD_CONTROL;
        else if (k == L"alt") *mods |= MOD_ALT;
        else if (k == L"shift") *mods |= MOD_SHIFT;
        else if (k == L"win" || k == L"windows") *mods |= MOD_WIN;
        else if (k == L"space") *vk = VK_SPACE;
        else if (k.size() == 1 && iswalnum(k[0])) *vk = (UINT)towupper(k[0]);
        else if (k[0] == L'f' && k.size() <= 3) {
            int n = _wtoi(k.c_str() + 1);
            if (n >= 1 && n <= 24) *vk = VK_F1 + n - 1;
        }
    };
    for (wchar_t c : text) {
        if (c == L'+') {
            flush(token);
            token.clear();
        } else {
            token += c;
        }
    }
    flush(token);
    return *vk != 0;
}

static void RegisterAppHotkey() {
    UnregisterHotKey(g_controller, 1);
    UINT mods, vk;
    if (!ParseHotkey(g_settings.hotkey, &mods, &vk)) return;
    if (RegisterHotKey(g_controller, 1, mods | MOD_NOREPEAT, vk)) return;
    FFLOG(L"Hotkey %ls is taken (%u)", g_settings.hotkey.c_str(), GetLastError());
    // Another program (or Windows itself) owns it: use the first free one of these.
    for (const wchar_t* alt : {L"Ctrl+Alt+F", L"Ctrl+Alt+D", L"Win+Alt+Z", L"Ctrl+Shift+Space"}) {
        if (ParseHotkey(alt, &mods, &vk) && RegisterHotKey(g_controller, 1, mods | MOD_NOREPEAT, vk)) {
            FFLOG(L"Using %ls instead", alt);
            return;
        }
    }
}

static void EnterOverlay() {
    if (g_overlay || g_folders.empty()) return;
    ClosePanel(false);
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (!g_backdrop) {
        g_backdrop = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kBackdropClass, L"", WS_POPUP, vx, vy, vw, vh, nullptr, nullptr, g_module, nullptr);
        if (!g_backdrop) return;
        SetLayeredWindowAttributes(g_backdrop, 0, 120, LWA_ALPHA);
    }
    g_overlay = true;
    SetWindowPos(g_backdrop, HWND_TOPMOST, vx, vy, vw, vh, SWP_SHOWWINDOW);
    UpdateVisibility(false);
    g_allowZ++;
    for (auto& fp : g_folders)
        if (fp->hwnd) SetWindowPos(fp->hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_allowZ--;
    SetForegroundWindow(g_backdrop);
    SetFocus(g_backdrop);
}

static void ExitOverlay() {
    if (!g_overlay) return;
    g_overlay = false;
    if (g_backdrop) ShowWindow(g_backdrop, SW_HIDE);
    g_allowZ++;
    for (auto& fp : g_folders)
        if (fp->hwnd) SetWindowPos(fp->hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_allowZ--;
    UpdateVisibility(false);
    PlaceTilesAboveDesktop();
}

static LRESULT CALLBACK BackdropWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_LBUTTONDOWN:
        case WM_RBUTTONUP:
            PostMessageW(g_controller, WM_APP_EXIT_OVERLAY, 0, 0);
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) PostMessageW(g_controller, WM_APP_EXIT_OVERLAY, 0, 0);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && !IsOurWindow((HWND)lp)) PostMessageW(g_controller, WM_APP_EXIT_OVERLAY, 0, 0);
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

#ifdef FF_STANDALONE
static void OpenSettingsUi();
static void OpenAboutUi(bool show = true);
#endif

static HMENU BuildFolderMenu(FFolder* f, UINT base, bool withGlobal) {
    HMENU size = CreatePopupMenu();
    struct {
        UINT id;
        int dip;
        StrId label;
    } sizes[] = {{base + CMD_SIZE_S, 48, S_Small}, {base + CMD_SIZE_M, 64, S_Medium}, {base + CMD_SIZE_L, 88, S_Large}, {base + CMD_SIZE_XL, 120, S_XLarge}};
    for (auto& s : sizes) AppendMenuW(size, MF_STRING | (f->tileSize == s.dip ? MF_CHECKED : 0) | (f->locked ? MF_GRAYED : 0), s.id, Str(s.label));

    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, base + CMD_OPEN, Str(S_Open));
    SetMenuDefaultItem(m, base + CMD_OPEN, FALSE);
    AppendMenuW(m, MF_STRING, base + CMD_RENAME, Str(S_Rename));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, base + CMD_ADD_FILES, Str(S_AddFiles));
    AppendMenuW(m, MF_STRING, base + CMD_ADD_FOLDER, Str(S_AddFolder));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, base + CMD_CHANGE_ICON, Str(S_ChangeIcon));
    AppendMenuW(m, MF_STRING, base + CMD_CHOOSE_IMAGE, Str(S_ChooseImage));
    AppendMenuW(m, MF_STRING | (f->icon.empty() ? MF_GRAYED : 0), base + CMD_RESET_ICON, Str(S_ResetIcon));
    AppendMenuW(m, MF_POPUP, (UINT_PTR)size, Str(S_Size));
    AppendMenuW(m, MF_STRING | (f->locked ? MF_CHECKED : 0), base + CMD_LOCK, Str(S_Lock));
    AppendLookMenus(m, f, base);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, base + CMD_DUPLICATE, Str(S_Duplicate));
    AppendMenuW(m, MF_STRING, base + CMD_DELETE, Str(S_Delete));
    if (withGlobal) {
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, base + CMD_NEW_FOLDER, Str(S_NewFolder));
        AppendMenuW(m, MF_STRING, base + CMD_NEW_LINKED, Tr(L"New folder from a disk folder…", L"תיקייה מרחפת מתיקייה במחשב…"));
#ifdef FF_STANDALONE
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, base + CMD_SETTINGS, Str(S_Settings));
        AppendMenuW(m, MF_STRING, base + CMD_ABOUT, Tr(L"About DeskNest", L"אודות DeskNest"));
        AppendMenuW(m, MF_STRING, base + CMD_EXIT_TEST, Str(S_ExitTestHost));
#endif
    }
    return m;
}

static void RunFolderCommand(int folderId, int cmd);

static void ShowTileMenu(FFolder* f, POINT pt) {
    if (PanelFolder()) ClosePanel(false);
    int folderId = f->id;
    HMENU m = BuildFolderMenu(f, 0, true);
    int cmd = RunMenu(m, pt, g_controller);
    DestroyMenu(m);  // also destroys the submenus
    RunFolderCommand(folderId, cmd);
}

static void RunFolderCommand(int folderId, int cmd) {
    FFolder* f = FindFolder(folderId);
    if (!f || g_quitting) return;
    HWND owner = g_controller;
    if (RunLookCommand(f, cmd, owner)) return;
    switch (cmd) {
        case CMD_OPEN: OpenPanel(f); break;
        case CMD_RENAME:
            BeginRename(f, TileRenameRect(f), f->dpi);
            break;
        case CMD_ADD_FILES: AddFolderItemsViaDialog(f, owner, false); break;
        case CMD_ADD_FOLDER: AddFolderItemsViaDialog(f, owner, true); break;
        case CMD_CHANGE_ICON: {
            std::wstring path = f->icon;
            int index = f->iconIndex;
            if (PickIconResource(owner, &path, &index)) {
                f = FindFolder(folderId);
                if (!f) break;
                f->icon = path;
                f->iconIndex = index;
                TileRefresh(f);
                MarkDirty();
            }
            break;
        }
        case CMD_CHOOSE_IMAGE: {
            std::wstring path;
            if (PickImageFile(owner, &path)) {
                f = FindFolder(folderId);
                if (!f) break;
                f->icon = path;
                f->iconIndex = 0;
                TileRefresh(f);
                MarkDirty();
            }
            break;
        }
        case CMD_RESET_ICON:
            f->icon.clear();
            f->iconIndex = 0;
            TileRefresh(f);
            MarkDirty();
            break;
        case CMD_SIZE_S: SetTileSize(f, 48); break;
        case CMD_SIZE_M: SetTileSize(f, 64); break;
        case CMD_SIZE_L: SetTileSize(f, 88); break;
        case CMD_SIZE_XL: SetTileSize(f, 120); break;
        case CMD_LOCK:
            f->locked = !f->locked;
            TileRefresh(f);
            MarkDirty();
            break;
        case CMD_DUPLICATE: {
            auto copy = NewFolderData(UniqueName(f->name + Str(S_CopySuffix)));
            copy->tileSize = f->tileSize;
            copy->panelW = f->panelW;
            copy->panelH = f->panelH;
            copy->icon = f->icon;
            copy->iconIndex = f->iconIndex;
            copy->linkedPath = f->linkedPath;
            copy->shape = f->shape;
            copy->hasColor = f->hasColor;
            copy->color = f->color;
            for (auto& it : f->items)
                if (f->linkedPath.empty() && !IsInDir(it.path, FolderDir(f))) copy->items.push_back(it);  // plain references
            copy->x = f->rc.left + Sc(24, f->dpi);
            copy->y = f->rc.top + Sc(24, f->dpi);
            std::vector<std::wstring> files = f->linkedPath.empty() ? ListDir(FolderDir(f)) : std::vector<std::wstring>();
            FFolder* nf = AddFolder(std::move(copy));
            if (nf && EnsureFolderDir(nf)) {
                ShellFileOp(owner, files, ShellOp::Copy, FolderDir(nf));
                nf = FindFolder(nf->id);
                if (nf) {
                    SyncFolderWithDir(nf);
                    TileRefresh(nf);
                }
            }
            break;
        }
        case CMD_DELETE: {
            wchar_t msg[1024];
            swprintf(msg, _countof(msg), Str(S_DeleteConfirm), f->name.c_str());
            if (MessageBoxRtl(owner, msg, MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) == IDOK && !g_quitting) {
                f = FindFolder(folderId);
                if (f) DeleteFolder(f);
            }
            break;
        }
        case CMD_NEW_FOLDER: {
            POINT at = {f->rc.right + Sc(40, f->dpi), (f->rc.top + f->rc.bottom) / 2};
            NewFolderWithRename(at);
            break;
        }
#ifdef FF_STANDALONE
        case CMD_ABOUT:
            OpenAboutUi();
            break;
        case CMD_SETTINGS:
            OpenSettingsUi();
            break;
#endif
        case CMD_EXIT_TEST:
            PostMessageW(g_controller, WM_APP_QUIT, 0, 0);
            break;
    }
}


#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// Automatic updates from GitHub releases
// Checks a minute after start and every 6 hours. A newer release's
// FloatingFoldersAppSetup.exe is downloaded over HTTPS from github.com, its
// SHA-256 checked against the digest GitHub publishes for the asset, and run
// silently; the installer replaces and restarts the app.
// ---------------------------------------------------------------------------

#ifndef FF_APP_VERSION
#define FF_APP_VERSION L"0.0.0"
#endif
static const wchar_t kReleasesApi[] = L"https://api.github.com/repos/TOP-SHEBAMITMACHIM/desknest/releases/latest";
static const wchar_t kSetupAsset[] = L"DeskNestSetup.exe";

struct UpdateResult {
    bool manual = false;
    bool ok = false;         // the check itself worked
    bool newer = false;      // a newer version exists
    std::wstring version;    // latest version
    std::wstring installer;  // downloaded + verified installer (empty if none)
};
static std::atomic<bool> g_updateRunning{false};

static bool HttpGet(const std::wstring& url, std::string* body, HANDLE file) {
    URL_COMPONENTS uc = {sizeof(uc)};
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host;
    uc.dwHostNameLength = _countof(host);
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = _countof(path);
    wchar_t extra[2048] = {};
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = _countof(extra);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return false;
    std::wstring object = std::wstring(path) + extra;
    HINTERNET session = WinHttpOpen(L"FloatingFolders-Updater/" FF_APP_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 60000);
    bool ok = false;
    HINTERNET conn = WinHttpConnect(session, host, uc.nPort, 0);
    HINTERNET req = conn ? WinHttpOpenRequest(conn, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (req && WinHttpSendRequest(req, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, nullptr)) {
        DWORD status = 0, len = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
        if (status == 200) {
            ok = true;
            char buf[16384];
            DWORD read = 0;
            size_t total = 0;
            while (WinHttpReadData(req, buf, sizeof(buf), &read) && read) {
                total += read;
                if (total > 64u * 1024 * 1024) {
                    ok = false;
                    break;
                }
                if (body) body->append(buf, read);
                DWORD written = 0;
                if (file && (!WriteFile(file, buf, read, &written, nullptr) || written != read)) {
                    ok = false;
                    break;
                }
            }
        } else {
            FFLOG(L"Update: HTTP %u for %ls", status, url.c_str());
        }
    }
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return ok;
}

static std::vector<int> ParseVersion(std::wstring v) {
    if (!v.empty() && (v[0] == L'v' || v[0] == L'V')) v.erase(0, 1);
    std::vector<int> parts;
    int cur = 0;
    bool any = false;
    for (wchar_t c : v) {
        if (c >= L'0' && c <= L'9') {
            cur = cur * 10 + (c - L'0');
            any = true;
        } else if (c == L'.') {
            parts.push_back(cur);
            cur = 0;
        } else {
            break;
        }
    }
    if (any) parts.push_back(cur);
    while (parts.size() < 3) parts.push_back(0);
    return parts;
}

static bool IsNewerVersion(const std::wstring& latest, const std::wstring& current) {
    return ParseVersion(latest) > ParseVersion(current);
}

static std::wstring Sha256File(const std::wstring& path) {
    std::wstring hex;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return hex;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0) {
        BYTE buf[65536];
        DWORD read = 0;
        while (ReadFile(f, buf, sizeof(buf), &read, nullptr) && read) BCryptHashData(hash, buf, read, 0);
        BYTE digest[32];
        if (BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0) {
            wchar_t two[3];
            for (BYTE b : digest) {
                swprintf(two, 3, L"%02x", b);
                hex += two;
            }
        }
    }
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    return hex;
}

static DWORD WINAPI UpdateThreadProc(LPVOID param) {
    auto* result = new UpdateResult();
    result->manual = param != nullptr;
    std::string body;
    if (HttpGet(kReleasesApi, &body, nullptr)) {
        JVal root;
        if (JParser(FromUtf8(body)).Parse(&root) && root.t == JVal::Obj) {
            result->ok = true;
            result->version = root.StrOr(L"tag_name", L"");
            if (!result->version.empty() && result->version[0] == L'v') result->version.erase(0, 1);
            result->newer = IsNewerVersion(result->version, FF_APP_VERSION);
            const JVal* assets = root.Get(L"assets");
            if (result->newer && assets && assets->t == JVal::Arr) {
                for (const JVal& a : assets->a) {
                    if (a.StrOr(L"name", L"") != kSetupAsset) continue;
                    std::wstring url = a.StrOr(L"browser_download_url", L"");
                    std::wstring digest = a.StrOr(L"digest", L"");  // "sha256:<hex>"
                    if (url.rfind(L"https://github.com/", 0) != 0) break;
                    wchar_t tmp[MAX_PATH];
                    GetTempPathW(MAX_PATH, tmp);
                    std::wstring dir = std::wstring(tmp) + L"FloatingFoldersUpdate";
                    CreateDirectoryW(dir.c_str(), nullptr);
                    std::wstring file = dir + L"\\DeskNestSetup-" + result->version + L".exe";
                    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (h == INVALID_HANDLE_VALUE) break;
                    bool got = HttpGet(url, nullptr, h);
                    CloseHandle(h);
                    bool verified = got;
                    if (got && digest.rfind(L"sha256:", 0) == 0) verified = _wcsicmp(Sha256File(file).c_str(), digest.c_str() + 7) == 0;
                    if (verified) {
                        result->installer = file;
                    } else {
                        FFLOG(L"Update: download failed or digest mismatch");
                        DeleteFileW(file.c_str());
                        result->ok = false;
                    }
                    break;
                }
            }
        }
    }
    g_updateRunning = false;
    if (!PostMessageW(g_controller, WM_APP_UPDATE_RESULT, 0, (LPARAM)result)) delete result;
    return 0;
}

static void StartUpdateCheck(bool manual) {
    bool expected = false;
    if (!g_updateRunning.compare_exchange_strong(expected, true)) return;
    HANDLE t = CreateThread(nullptr, 0, UpdateThreadProc, manual ? (LPVOID)1 : nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    else g_updateRunning = false;
}

static void TrayBalloon(const std::wstring& text);

static void OnUpdateResult(UpdateResult* r) {
    std::unique_ptr<UpdateResult> result(r);
    wchar_t msg[256];
    // A check the user asked for answers in a message box: Windows often hides
    // tray notifications (Focus, notifications off).
    auto tell = [](const wchar_t* text, UINT icon) {
        UINT rtl = g_settings.hebrew ? (MB_RTLREADING | MB_RIGHT) : 0;
        MessageBoxW(nullptr, text, L"DeskNest", MB_OK | MB_SETFOREGROUND | MB_TOPMOST | icon | rtl);
    };
    if (!result->ok) {
        if (result->manual) tell(Str(S_UpdateFailed), MB_ICONWARNING);
        return;
    }
    if (!result->newer) {
        if (result->manual) {
            swprintf(msg, _countof(msg), Str(S_UpToDate), FF_APP_VERSION);
            tell(msg, MB_ICONINFORMATION);
        }
        return;
    }
    if (result->installer.empty() || (!g_settings.autoUpdate && !result->manual)) return;
    swprintf(msg, _countof(msg), Str(S_UpdatingTo), result->version.c_str());
    TrayBalloon(msg);
    KillTimer(g_controller, TIMER_SAVE);
    SaveData();  // the installer stops this process
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\FloatingFolders", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(key, L"UpdatedFrom", 0, REG_SZ, (const BYTE*)FF_APP_VERSION, (DWORD)sizeof(FF_APP_VERSION));
        RegCloseKey(key);
    }
    ShellExecuteW(nullptr, L"open", result->installer.c_str(), L"/VERYSILENT /SUPPRESSMSGBOXES /NORESTART", nullptr, SW_HIDE);
}

// After an update, say so once.
static void AnnounceUpdateIfAny() {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\FloatingFolders", 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    wchar_t from[64] = {};
    DWORD size = sizeof(from);
    if (RegQueryValueExW(key, L"UpdatedFrom", nullptr, nullptr, (BYTE*)from, &size) == ERROR_SUCCESS) {
        RegDeleteValueW(key, L"UpdatedFrom");
        if (IsNewerVersion(FF_APP_VERSION, from)) {
            wchar_t msg[128];
            swprintf(msg, _countof(msg), Str(S_Updated), FF_APP_VERSION);
            TrayBalloon(msg);
        }
    }
    RegCloseKey(key);
}
#endif

#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// Notification-area (tray) icon: every folder's menu, plus new folder,
// show/hide, settings and exit.
// ---------------------------------------------------------------------------

static NOTIFYICONDATAW g_nid;
static HICON g_trayIcon;
static UINT g_taskbarCreatedMsg;

static void TrayAdd() {
    if (!g_trayIcon) {
        int cx = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
        g_trayIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, cx, cx, 0);
    }
    g_nid = {};
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_controller;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_APP_TRAY;
    g_nid.hIcon = g_trayIcon ? g_trayIcon : LoadIconW(nullptr, IDI_APPLICATION);
    std::wstring tip = std::wstring(L"DeskNest ") + FF_APP_VERSION;
    wcsncpy_s(g_nid.szTip, _countof(g_nid.szTip), tip.c_str(), _TRUNCATE);
    if (!Shell_NotifyIconW(NIM_ADD, &g_nid)) FFLOG(L"Tray icon couldn't be added (%u)", GetLastError());
}

static void TrayBalloon(const std::wstring& text) {
    if (!g_nid.hWnd) return;
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_INFO;
    n.dwInfoFlags = NIIF_INFO;
    wcscpy_s(n.szInfoTitle, _countof(n.szInfoTitle), L"DeskNest");
    wcsncpy_s(n.szInfo, _countof(n.szInfo), text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static void TrayRemove() {
    if (g_nid.hWnd) Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_nid.hWnd = nullptr;
    if (g_trayIcon) {
        DestroyIcon(g_trayIcon);
        g_trayIcon = nullptr;
    }
}

static void ShowTrayMenu() {
    ClosePanel(false);
    POINT pt;
    GetCursorPos(&pt);
    HMENU m = CreatePopupMenu();
    std::vector<int> ids;
    for (size_t i = 0; i < g_folders.size() && i < 60; i++) {
        FFolder* f = g_folders[i].get();
        HMENU sub = BuildFolderMenu(f, (UINT)(1000 * (i + 1)), false);
        AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, f->name.c_str());
        ids.push_back(f->id);
    }
    if (!ids.empty()) AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, CMD_NEW_FOLDER, Str(S_NewFolder));
    AppendMenuW(m, MF_STRING, CMD_NEW_LINKED, Tr(L"New folder from a disk folder…", L"תיקייה מרחפת מתיקייה במחשב…"));
    AppendMenuW(m, MF_STRING | (g_userHidden ? 0 : MF_CHECKED), CMD_TOGGLE_SHOW, Str(S_ShowFolders));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, CMD_SETTINGS, Str(S_Settings));
    AppendMenuW(m, MF_STRING, CMD_CHECK_UPDATES, Str(S_CheckUpdates));
    AppendMenuW(m, MF_STRING, CMD_ABOUT, Tr(L"About DeskNest", L"אודות DeskNest"));
    AppendMenuW(m, MF_STRING, CMD_EXIT_TEST, Str(S_ExitTestHost));
    int cmd = RunMenu(m, pt, g_controller);
    DestroyMenu(m);
    if (g_quitting || !cmd) return;
    if (cmd >= 1000) {
        size_t index = (size_t)(cmd / 1000 - 1);
        if (index < ids.size()) {
            if (cmd % 1000 == CMD_OPEN || cmd % 1000 == CMD_RENAME) {
                // The folder may be hidden or covered: bring the folders up first.
                g_userHidden = false;
                g_desktopActive = true;
                UpdateVisibility(false);
            }
            RunFolderCommand(ids[index], cmd % 1000);
        }
        return;
    }
    switch (cmd) {
        case CMD_NEW_FOLDER: {
            g_userHidden = false;
            POINT origin = {0, 0};
            MONITORINFO mi = {sizeof(mi)};
            GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
            POINT at = {(mi.rcWork.left + mi.rcWork.right) / 2, (mi.rcWork.top + mi.rcWork.bottom) / 3};
            NewFolderWithRename(at);
            break;
        }
        case CMD_TOGGLE_SHOW:
            g_userHidden = !g_userHidden;
            UpdateVisibility(true);
            break;
        case CMD_NEW_LINKED: {
            POINT origin = {0, 0};
            MONITORINFO mi = {sizeof(mi)};
            GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
            POINT at = {(mi.rcWork.left + mi.rcWork.right) / 2, (mi.rcWork.top + mi.rcWork.bottom) / 3};
            NewLinkedFolderAt(at, g_controller);
            break;
        }
        case CMD_CHECK_UPDATES:
            StartUpdateCheck(true);
            break;
        case CMD_ABOUT:
            OpenAboutUi();
            break;
        case CMD_SETTINGS:
            OpenSettingsUi();
            break;
        case CMD_EXIT_TEST:
            PostMessageW(g_controller, WM_APP_QUIT, 0, 0);
            break;
    }
}
#endif

#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// Settings window: style cards on top, a few general options below. All drawn
// with GDI+ (no stock controls); every change is saved and applied at once.
// ---------------------------------------------------------------------------

static void ApplySettings(bool initial);

static const wchar_t kSettingsClass[] = L"FloatingFolders.Settings";
static HWND g_settingsWnd;
static DWORD g_settingsWriteTick;

static void SetSettingValue(const wchar_t* key, JVal v) {
    if (g_settingsFile.t != JVal::Obj) {
        g_settingsFile = JVal();
        g_settingsFile.t = JVal::Obj;
    }
    for (auto& kv : g_settingsFile.o) {
        if (kv.first == key) {
            kv.second = std::move(v);
            return;
        }
    }
    g_settingsFile.o.emplace_back(key, std::move(v));
}

static JVal JStr(const std::wstring& s) {
    JVal v;
    v.t = JVal::Str;
    v.s = s;
    return v;
}

static JVal JNum(int n) {
    JVal v;
    v.t = JVal::Num;
    v.n = n;
    return v;
}

static JVal JBool(bool b) {
    JVal v;
    v.t = JVal::Bool;
    v.b = b;
    return v;
}

static void WriteSettingsFile() {
    std::wstring j = L"{\n";
    for (size_t i = 0; i < g_settingsFile.o.size(); i++) {
        const auto& [key, v] = g_settingsFile.o[i];
        j += L"  ";
        JEscape(j, key);
        j += L": ";
        if (v.t == JVal::Str)
            JEscape(j, v.s);
        else if (v.t == JVal::Num)
            j += std::to_wstring(std::lround(v.n));
        else if (v.t == JVal::Bool)
            j += v.b ? L"true" : L"false";
        else
            j += L"null";
        j += i + 1 < g_settingsFile.o.size() ? L",\n" : L"\n";
    }
    j += L"}\n";
    std::string utf8 = ToUtf8(j);
    std::wstring tmp = g_settingsPath + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
    g_settingsWriteTick = GetTickCount();
    MoveFileExW(tmp.c_str(), g_settingsPath.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// ---- start with Windows (HKCU Run) ----
static const wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

static bool StartsWithWindows() {
    return !RegString(HKEY_CURRENT_USER, kRunKey, L"DeskNest").empty();
}

static void SetStartWithWindows(bool on) {
    if (on) {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        RegSetString(kRunKey, L"DeskNest", std::wstring(L"\"") + exe + L"\"");
    } else {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, L"DeskNest");
    }
}

// ---- styles ----
struct StyleDef {
    const wchar_t* theme;
    const wchar_t* shape;
    const wchar_t* en;
    const wchar_t* he;
};

static const StyleDef kStyles[] = {
    {L"auto", L"rounded", L"Automatic", L"אוטומטי"},
    {L"dark", L"rounded", L"Dark", L"כהה"},
    {L"light", L"rounded", L"Light", L"בהיר"},
    {L"glass", L"rounded", L"Colorful", L"צבעוני"},
    {L"glass", L"circle", L"Colorful circles", L"עיגולים צבעוניים"},
    {L"clear", L"circle", L"Clear circles", L"עיגולים שקופים"},
    {L"dark", L"none", L"Minimal", L"מינימלי"},
};
static const int kStyleCount = (int)(sizeof(kStyles) / sizeof(kStyles[0]));

// ---- general options ----
struct OptChoice {
    const wchar_t* value;
    const wchar_t* en;
    const wchar_t* he;
};
struct OptRow {
    const wchar_t* key;  // settings key, or "@autostart"
    const wchar_t* en;
    const wchar_t* he;
    bool isSwitch;
    bool switchDefault;
    std::vector<OptChoice> choices;  // for choice rows (value is the stored string, or a number for iconSize)
};

static const std::vector<OptRow>& OptionRows() {
    static const std::vector<OptRow> rows = {
        {L"language", L"Language", L"שפה", false, false, {{L"auto", L"Automatic", L"אוטומטי"}, {L"he", L"עברית", L"עברית"}, {L"en", L"English", L"English"}}},
        {L"visibilityMode", L"Show folders", L"מתי להציג", false, false,
         {{L"desktopLayer", L"On the desktop", L"על שולחן העבודה"}, {L"desktopFocused", L"When the desktop is active", L"כששולחן העבודה פעיל"}}},
        {L"behavior.openFolderWith", L"Open a folder", L"פתיחת תיקייה", false, false,
         {{L"doubleClick", L"Double click", L"לחיצה כפולה"}, {L"singleClick", L"Single click", L"לחיצה אחת"}}},
        {L"appearance.iconSize", L"Icon size", L"גודל סמלים", false, false, {{L"40", L"Small", L"קטן"}, {L"48", L"Medium", L"בינוני"}, {L"64", L"Large", L"גדול"}}},
        {L"hotkey", L"All folders hotkey", L"קיצור לכל התיקיות", false, false,
         {{L"Ctrl+Alt+F", L"Ctrl+Alt+F", L"Ctrl+Alt+F"},
          {L"Ctrl+Alt+D", L"Ctrl+Alt+D", L"Ctrl+Alt+D"},
          {L"Win+Alt+Z", L"Win+Alt+Z", L"Win+Alt+Z"},
          {L"", L"None", L"ללא"}}},
        {L"appearance.showLabels", L"Names under folders", L"שם מתחת לתיקייה", true, true, {}},
        {L"appearance.animations", L"Animations", L"אנימציות", true, true, {}},
        {L"behavior.closeAfterLaunch", L"Close after launching", L"סגירה אחרי הפעלה", true, true, {}},
        {L"autoUpdate", L"Automatic updates", L"עדכונים אוטומטיים", true, true, {}},
        {L"@autostart", L"Start with Windows", L"הפעלה עם Windows", true, true, {}},
    };
    return rows;
}

static std::wstring OptCurrentValue(const OptRow& row) {
    if (row.key == std::wstring(L"appearance.iconSize")) return std::to_wstring(g_settings.iconSize);
    return SettingStr(row.key, row.choices.empty() ? L"" : row.choices[0].value);
}

static bool OptSwitchOn(const OptRow& row) {
    if (row.key == std::wstring(L"@autostart")) return StartsWithWindows();
    return SettingInt(row.key, row.switchDefault ? 1 : 0) != 0;
}

struct SettingsUiState {
    int hoverCard = -1;
    int hoverRow = -1;
    bool hoverLink = false;
    std::vector<RECT> cards;
    std::vector<RECT> rows;      // whole row
    std::vector<RECT> controls;  // pill / switch
    RECT link = {};
    int generalTop = 0;
};
static SettingsUiState g_sui;

static int CurrentStyleIndex() {
    for (int i = 0; i < kStyleCount; i++)
        if (g_settings.theme == kStyles[i].theme && g_settings.bubbleShape == kStyles[i].shape) return i;
    return -1;
}

static const int kCardCols = 4, kCardW = 168, kCardH = 140, kGap = 12, kPad = 24, kRowH = 44;

static int SettingsClientHeightDip() {
    int cardRows = (kStyleCount + kCardCols - 1) / kCardCols;
    int optRows = ((int)OptionRows().size() + 1) / 2;
    return 84 + cardRows * (kCardH + kGap) + 44 + optRows * kRowH + 16 + 28 + 18;
}

static void SettingsLayout(HWND hwnd) {
    int dpi = GetDpiForWindow(hwnd);
    RECT rc;
    GetClientRect(hwnd, &rc);
    bool rtl = g_settings.hebrew;
    int pad = Sc(kPad, dpi), gap = Sc(kGap, dpi), top = Sc(84, dpi);
    int cw = (rc.right - pad * 2 - gap * (kCardCols - 1)) / kCardCols, ch = Sc(kCardH, dpi);
    g_sui.cards.clear();
    for (int i = 0; i < kStyleCount; i++) {
        int c = i % kCardCols, r = i / kCardCols;
        if (rtl) c = kCardCols - 1 - c;
        int x = pad + c * (cw + gap), y = top + r * (ch + gap);
        g_sui.cards.push_back({x, y, x + cw, y + ch});
    }
    int cardRows = (kStyleCount + kCardCols - 1) / kCardCols;
    g_sui.generalTop = top + cardRows * (ch + gap) + Sc(8, dpi);
    int y0 = g_sui.generalTop + Sc(36, dpi);
    int colW = (rc.right - pad * 2 - gap) / 2, rowH = Sc(kRowH, dpi);
    g_sui.rows.clear();
    g_sui.controls.clear();
    const auto& rows = OptionRows();
    for (size_t i = 0; i < rows.size(); i++) {
        // Choices fill the first column, switches the second (mirrored in RTL).
        int col, r;
        int choiceCount = 0;
        for (auto& row : rows)
            if (!row.isSwitch) choiceCount++;
        if (!rows[i].isSwitch) {
            col = 0;
            r = (int)i;
        } else {
            col = 1;
            r = (int)i - choiceCount;
        }
        if (rtl) col = 1 - col;
        int x = pad + col * (colW + gap), y = y0 + r * rowH;
        RECT row = {x, y, x + colW, y + rowH - Sc(6, dpi)};
        g_sui.rows.push_back(row);
        int cy = (row.top + row.bottom) / 2;
        RECT ctl;
        if (rows[i].isSwitch) {
            int sw = Sc(40, dpi), sh = Sc(20, dpi);
            ctl = rtl ? RECT{row.left + Sc(12, dpi), cy - sh / 2, row.left + Sc(12, dpi) + sw, cy + sh / 2} : RECT{row.right - Sc(12, dpi) - sw, cy - sh / 2, row.right - Sc(12, dpi), cy + sh / 2};
        } else {
            int pw = colW * 46 / 100, ph = Sc(28, dpi);
            ctl = rtl ? RECT{row.left + Sc(8, dpi), cy - ph / 2, row.left + Sc(8, dpi) + pw, cy + ph / 2} : RECT{row.right - Sc(8, dpi) - pw, cy - ph / 2, row.right - Sc(8, dpi), cy + ph / 2};
        }
        g_sui.controls.push_back(ctl);
    }
    int optRows = ((int)rows.size() + 1) / 2;
    int ly = y0 + optRows * rowH + Sc(10, dpi);
    g_sui.link = {pad, ly, rc.right - pad, ly + Sc(28, dpi)};
}

static void DrawStyleBubble(Gdiplus::Graphics& g, const Gdiplus::RectF& b, const std::wstring& shape, COLORREF color, int alpha, int seed) {
    Gdiplus::GraphicsPath path;
    if (shape == L"circle")
        path.AddEllipse(b);
    else
        AddRoundRect(path, b, b.Width * 0.3f);
    if (shape != L"none") {
        Gdiplus::SolidBrush fill(ColorA(color, alpha));
        g.FillPath(&fill, &path);
        Gdiplus::Pen border(Gdiplus::Color(90, 255, 255, 255), 1.0f);
        g.DrawPath(&border, &path);
    }
    static const COLORREF tiles[] = {RGB(255, 107, 107), RGB(255, 194, 75), RGB(46, 211, 183), RGB(79, 195, 247)};
    float inset = b.Width * (shape == L"none" ? 0.08f : 0.24f), gap = b.Width * 0.08f;
    float cell = (b.Width - inset * 2 - gap) / 2;
    for (int i = 0; i < 4; i++) {
        Gdiplus::RectF t(b.X + inset + (i % 2) * (cell + gap), b.Y + inset + (i / 2) * (cell + gap), cell, cell);
        Gdiplus::GraphicsPath tp;
        AddRoundRect(tp, t, cell * 0.28f);
        Gdiplus::SolidBrush tb(ColorA(tiles[(i + seed) % 4], 255));
        g.FillPath(&tb, &tp);
    }
}

struct SettingsColors {
    bool dark;
    COLORREF bg, card, text, sub, accent, line;
};

static SettingsColors GetSettingsColors() {
    SettingsColors c;
    c.dark = !WindowsUsesLightTheme();
    c.bg = c.dark ? RGB(32, 32, 32) : RGB(243, 243, 243);
    c.card = c.dark ? RGB(43, 43, 43) : RGB(255, 255, 255);
    c.text = c.dark ? RGB(255, 255, 255) : RGB(26, 26, 26);
    c.sub = c.dark ? RGB(170, 170, 170) : RGB(96, 96, 96);
    c.line = c.dark ? RGB(60, 60, 60) : RGB(225, 225, 225);
    DWORD argb = 0;
    BOOL opaque = FALSE;
    c.accent = SUCCEEDED(DwmGetColorizationColor(&argb, &opaque)) ? RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF) : RGB(0, 120, 212);
    return c;
}

static Gdiplus::RectF RF(const RECT& r) {
    return Gdiplus::RectF((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top));
}

static void PaintSettings(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int dpi = GetDpiForWindow(hwnd);
    SettingsColors col = GetSettingsColors();
    bool rtl = g_settings.hebrew;
    Surface s;
    if (!s.Ensure(rc.right, rc.bottom)) return;
    {
        Gdiplus::Bitmap canvas(rc.right, rc.bottom, rc.right * 4, PixelFormat32bppPARGB, (BYTE*)s.bits);
        Gdiplus::Graphics g(&canvas);
        SetupGraphics(g);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.Clear(ColorA(col.bg, 255));
        float pad = Scf(kPad, dpi);
        auto heading = [&](const wchar_t* t, float y, float px, bool bold, COLORREF c) {
            TextOpts o;
            o.px = px;
            o.bold = bold;
            o.lines = 1;
            o.center = false;
            DrawText2(g, t, Gdiplus::RectF(pad, y, rc.right - pad * 2, px * 1.6f), c, 255, o);
        };
        heading(Tr(L"Style", L"סגנון"), Scf(18, dpi), Scf(22, dpi), true, col.text);
        heading(Tr(L"Pick how your folders look.", L"בחר איך התיקיות ייראו."), Scf(52, dpi), Scf(13, dpi), false, col.sub);

        // Style cards.
        int current = CurrentStyleIndex();
        for (int i = 0; i < kStyleCount; i++) {
            Gdiplus::RectF card = RF(g_sui.cards[i]);
            Gdiplus::GraphicsPath cp;
            AddRoundRect(cp, card, Scf(10, dpi));
            Gdiplus::SolidBrush cb(ColorA(col.card, 255));
            g.FillPath(&cb, &cp);
            if (i == g_sui.hoverCard && i != current) {
                Gdiplus::SolidBrush hb(col.dark ? Gdiplus::Color(14, 255, 255, 255) : Gdiplus::Color(10, 0, 0, 0));
                g.FillPath(&hb, &cp);
            }
            Gdiplus::Pen outline(i == current ? ColorA(col.accent, 255) : ColorA(col.line, 255), i == current ? Scf(2.5f, dpi) : Scf(1, dpi));
            g.DrawPath(&outline, &cp);
            float pp = Scf(8, dpi);
            Gdiplus::RectF prev(card.X + pp, card.Y + pp, card.Width - pp * 2, card.Height - Scf(40, dpi));
            Gdiplus::GraphicsPath pv;
            AddRoundRect(pv, prev, Scf(7, dpi));
            Gdiplus::LinearGradientBrush wall(Gdiplus::PointF(prev.X, prev.Y), Gdiplus::PointF(prev.X + prev.Width, prev.Y + prev.Height), Gdiplus::Color(255, 58, 123, 213),
                                              Gdiplus::Color(255, 127, 83, 172));
            g.FillPath(&wall, &pv);
            const StyleDef& st = kStyles[i];
            float bs = std::min(prev.Height * 0.62f, prev.Width * 0.3f);
            float cy = prev.Y + (prev.Height - bs) / 2;
            Gdiplus::RectF b1(prev.X + prev.Width / 2 - bs - Scf(6, dpi), cy, bs, bs), b2(prev.X + prev.Width / 2 + Scf(6, dpi), cy, bs, bs);
            std::wstring theme = st.theme;
            COLORREF c1 = RGB(0x20, 0x24, 0x28), c2 = c1;
            int alpha = 170;
            if (theme == L"light") c1 = c2 = RGB(0xF3, 0xF4, 0xF7), alpha = 200;
            if (theme == L"auto") c2 = RGB(0xF3, 0xF4, 0xF7);
            if (theme == L"glass") c1 = kPalette[0], c2 = kPalette[5], alpha = 200;
            if (theme == L"clear") c1 = c2 = RGB(255, 255, 255), alpha = 60;
            DrawStyleBubble(g, b1, st.shape, c1, alpha, 0);
            DrawStyleBubble(g, b2, st.shape, c2, alpha, 2);
            TextOpts name;
            name.px = Scf(13, dpi);
            name.lines = 1;
            DrawText2(g, Tr(st.en, st.he), Gdiplus::RectF(card.X, card.Y + card.Height - Scf(34, dpi), card.Width, Scf(28, dpi)), col.text, 255, name);
            if (i == current) {
                float d = Scf(18, dpi);
                Gdiplus::RectF badge(rtl ? card.X + Scf(8, dpi) : card.X + card.Width - d - Scf(8, dpi), card.Y + card.Height - d - Scf(9, dpi), d, d);
                Gdiplus::SolidBrush ab(ColorA(col.accent, 255));
                g.FillEllipse(&ab, badge);
                Gdiplus::Pen ck(Gdiplus::Color(255, 255, 255, 255), Scf(2, dpi));
                ck.SetStartCap(Gdiplus::LineCapRound);
                ck.SetEndCap(Gdiplus::LineCapRound);
                Gdiplus::PointF pts[] = {{badge.X + d * 0.28f, badge.Y + d * 0.52f}, {badge.X + d * 0.44f, badge.Y + d * 0.68f}, {badge.X + d * 0.74f, badge.Y + d * 0.34f}};
                g.DrawLines(&ck, pts, 3);
            }
        }

        // General options.
        heading(Tr(L"General", L"כללי"), (float)g_sui.generalTop, Scf(17, dpi), true, col.text);
        const auto& rows = OptionRows();
        for (size_t i = 0; i < rows.size(); i++) {
            const OptRow& row = rows[i];
            Gdiplus::RectF rr = RF(g_sui.rows[i]);
            Gdiplus::GraphicsPath rp;
            AddRoundRect(rp, rr, Scf(8, dpi));
            Gdiplus::SolidBrush rb(ColorA(col.card, 255));
            g.FillPath(&rb, &rp);
            if ((int)i == g_sui.hoverRow) {
                Gdiplus::SolidBrush hb(col.dark ? Gdiplus::Color(12, 255, 255, 255) : Gdiplus::Color(8, 0, 0, 0));
                g.FillPath(&hb, &rp);
            }
            TextOpts lo;
            lo.px = Scf(13, dpi);
            lo.lines = 1;
            lo.center = false;
            Gdiplus::RectF ctl = RF(g_sui.controls[i]);
            float lx = rtl ? ctl.X + ctl.Width + Scf(10, dpi) : rr.X + Scf(14, dpi);
            float lw = rtl ? rr.X + rr.Width - Scf(14, dpi) - lx : ctl.X - Scf(10, dpi) - lx;
            DrawText2(g, Tr(row.en, row.he), Gdiplus::RectF(lx, rr.Y, lw, rr.Height), col.text, 255, lo);
            if (row.isSwitch) {
                bool on = OptSwitchOn(row);
                Gdiplus::GraphicsPath tp;
                AddRoundRect(tp, ctl, ctl.Height / 2);
                if (on) {
                    Gdiplus::SolidBrush tb(ColorA(col.accent, 255));
                    g.FillPath(&tb, &tp);
                } else {
                    Gdiplus::Pen tpn(ColorA(col.sub, 255), Scf(1.2f, dpi));
                    g.DrawPath(&tpn, &tp);
                }
                float k = ctl.Height - Scf(8, dpi);
                bool knobRight = on != rtl;
                Gdiplus::RectF knob(knobRight ? ctl.X + ctl.Width - k - Scf(4, dpi) : ctl.X + Scf(4, dpi), ctl.Y + Scf(4, dpi), k, k);
                Gdiplus::SolidBrush kb(on ? Gdiplus::Color(255, 255, 255, 255) : ColorA(col.sub, 255));
                g.FillEllipse(&kb, knob);
            } else {
                Gdiplus::GraphicsPath pp;
                AddRoundRect(pp, ctl, Scf(6, dpi));
                Gdiplus::SolidBrush pb(col.dark ? Gdiplus::Color(255, 55, 55, 55) : Gdiplus::Color(255, 246, 246, 246));
                g.FillPath(&pb, &pp);
                Gdiplus::Pen pl(ColorA(col.line, 255), Scf(1, dpi));
                g.DrawPath(&pl, &pp);
                std::wstring cur = OptCurrentValue(row), label = cur;
                for (auto& c : row.choices)
                    if (cur == c.value) label = Tr(c.en, c.he);
                TextOpts po;
                po.px = Scf(13, dpi);
                po.lines = 1;
                po.center = false;
                float chev = Scf(18, dpi);
                Gdiplus::RectF tr(rtl ? ctl.X + chev : ctl.X + Scf(10, dpi), ctl.Y, ctl.Width - chev - Scf(10, dpi), ctl.Height);
                DrawText2(g, label, tr, col.text, 255, po);
                // Chevron.
                float cx = rtl ? ctl.X + Scf(10, dpi) : ctl.X + ctl.Width - Scf(12, dpi), cyy = ctl.Y + ctl.Height / 2;
                Gdiplus::Pen cv(ColorA(col.sub, 255), Scf(1.5f, dpi));
                cv.SetStartCap(Gdiplus::LineCapRound);
                cv.SetEndCap(Gdiplus::LineCapRound);
                g.DrawLine(&cv, cx - Scf(4, dpi), cyy - Scf(2, dpi), cx, cyy + Scf(2, dpi));
                g.DrawLine(&cv, cx, cyy + Scf(2, dpi), cx + Scf(4, dpi), cyy - Scf(2, dpi));
            }
        }

        TextOpts lo;
        lo.px = Scf(13, dpi);
        lo.lines = 1;
        lo.center = false;
        DrawText2(g, Tr(L"Advanced settings…", L"הגדרות מתקדמות…"), RF(g_sui.link), g_sui.hoverLink ? col.accent : col.sub, 255, lo);
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, s.dc, 0, 0, SRCCOPY);
    s.Destroy();
}

static int HitIndex(const std::vector<RECT>& v, int x, int y) {
    for (int i = 0; i < (int)v.size(); i++)
        if (PointInRect(v[i], x, y)) return i;
    return -1;
}

static bool HitLink(HWND hwnd, int x, int y) {
    int w = Sc(200, GetDpiForWindow(hwnd));
    if (!PointInRect(g_sui.link, x, y)) return false;
    return g_settings.hebrew ? x > g_sui.link.right - w : x < g_sui.link.left + w;
}

static void RebuildSettingsWindow(HWND hwnd);

static void OnOptionClick(HWND hwnd, int index) {
    const OptRow& row = OptionRows()[index];
    if (row.isSwitch) {
        bool on = !OptSwitchOn(row);
        if (row.key == std::wstring(L"@autostart")) {
            SetStartWithWindows(on);
        } else {
            SetSettingValue(row.key, JBool(on));
            WriteSettingsFile();
            ApplySettings(false);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    HMENU m = CreatePopupMenu();
    std::wstring cur = OptCurrentValue(row);
    for (size_t i = 0; i < row.choices.size(); i++)
        AppendMenuW(m, MF_STRING | (cur == row.choices[i].value ? MF_CHECKED : 0), (UINT)(i + 1), Tr(row.choices[i].en, row.choices[i].he));
    RECT ctl = g_sui.controls[index];
    POINT pt = {g_settings.hebrew ? ctl.right : ctl.left, ctl.bottom};
    ClientToScreen(hwnd, &pt);
    int cmd;
    {
        ModalScope modal;
        cmd = TrackPopupMenuEx(m, TPM_RETURNCMD | (g_settings.hebrew ? TPM_RIGHTALIGN | TPM_LAYOUTRTL : TPM_LEFTALIGN), pt.x, pt.y, hwnd, nullptr);
    }
    DestroyMenu(m);
    if (cmd <= 0) return;
    const OptChoice& c = row.choices[cmd - 1];
    if (row.key == std::wstring(L"appearance.iconSize"))
        SetSettingValue(row.key, JNum(_wtoi(c.value)));
    else
        SetSettingValue(row.key, JStr(c.value));
    WriteSettingsFile();
    ApplySettings(false);
    if (row.key == std::wstring(L"language"))
        RebuildSettingsWindow(hwnd);  // new language and direction
    else
        InvalidateRect(hwnd, nullptr, FALSE);
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
        case WM_SIZE:
            SettingsLayout(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_DPICHANGED: {
            RECT* r = (RECT*)lp;
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintSettings(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            int card = HitIndex(g_sui.cards, x, y), row = HitIndex(g_sui.rows, x, y);
            bool link = HitLink(hwnd, x, y);
            if (card != g_sui.hoverCard || row != g_sui.hoverRow || link != g_sui.hoverLink) {
                g_sui.hoverCard = card;
                g_sui.hoverRow = row;
                g_sui.hoverLink = link;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            SetCursor(LoadCursorW(nullptr, (card >= 0 || row >= 0 || link) ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) return TRUE;
            break;
        case WM_MOUSELEAVE:
            g_sui.hoverCard = g_sui.hoverRow = -1;
            g_sui.hoverLink = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            int card = HitIndex(g_sui.cards, x, y), row = HitIndex(g_sui.rows, x, y);
            if (card >= 0) {
                SetSettingValue(L"theme", JStr(kStyles[card].theme));
                SetSettingValue(L"appearance.bubbleShape", JStr(kStyles[card].shape));
                WriteSettingsFile();
                ApplySettings(false);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (row >= 0) {
                OnOptionClick(hwnd, row);
            } else if (HitLink(hwnd, x, y)) {
                WriteSettingsFile();
                OpenSettingsFile();
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) DestroyWindow(hwnd);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == IDCANCEL) DestroyWindow(hwnd);
            return 0;
        case WM_SETTINGCHANGE:
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case WM_DESTROY:
            if (g_settingsWnd == hwnd) g_settingsWnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenSettingsUiAt(const POINT* topLeft, bool show = true) {
    if (g_settingsWnd && show) {
        ShowWindow(g_settingsWnd, SW_RESTORE);
        SetForegroundWindow(g_settingsWnd);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = SettingsWndProc;
        wc.hInstance = g_module;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kSettingsClass;
        wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
        registered = RegisterClassExW(&wc) != 0;
    }
    POINT pt;
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(topLeft ? *topLeft : pt, MONITOR_DEFAULTTONEAREST);
    int dpi = MonitorDpi(mon);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    DWORD ex = WS_EX_APPWINDOW;
    RECT want = {0, 0, Sc(kPad * 2 + kCardCols * kCardW + (kCardCols - 1) * kGap, dpi), Sc(SettingsClientHeightDip(), dpi)};
    AdjustWindowRectExForDpi(&want, style, FALSE, ex, dpi);
    int w = want.right - want.left, h = want.bottom - want.top;
    int x = topLeft ? topLeft->x : (mi.rcWork.left + mi.rcWork.right - w) / 2;
    int y = topLeft ? topLeft->y : (mi.rcWork.top + mi.rcWork.bottom - h) / 2;
    g_settingsWnd = CreateWindowExW(ex, kSettingsClass, L"DeskNest", style, x, y, w, h, nullptr, nullptr, g_module, nullptr);
    if (!g_settingsWnd) return;
    BOOL darkTitle = !WindowsUsesLightTheme();
    DwmSetWindowAttribute(g_settingsWnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkTitle, sizeof(darkTitle));
    if (!show) return;
    ShowWindow(g_settingsWnd, SW_SHOW);
    SetForegroundWindow(g_settingsWnd);
}

static void OpenSettingsUi() {
    OpenSettingsUiAt(nullptr);
}

static void RebuildSettingsWindow(HWND hwnd) {
    RECT rc;
    GetWindowRect(hwnd, &rc);
    POINT at = {rc.left, rc.top};
    DestroyWindow(hwnd);
    OpenSettingsUiAt(&at);
}
#endif

#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// About window
// ---------------------------------------------------------------------------

static const wchar_t kAboutClass[] = L"FloatingFolders.About";
static HWND g_aboutWnd;
static const wchar_t kAuthorForumUrl[] = L"https://mitmachim.top/user/טופ-שבמתמחים";
static const wchar_t kAuthorGitHubUrl[] = L"https://github.com/TOP-SHEBAMITMACHIM";
static const wchar_t kProjectUrl[] = L"https://github.com/TOP-SHEBAMITMACHIM/desknest";

struct AboutLink {
    RECT rc;
    const wchar_t* url;
    const wchar_t* en;
    const wchar_t* he;
    bool primary;
};
static std::vector<AboutLink> g_aboutLinks;
static int g_aboutHover = -1;

static void AboutLayout(HWND hwnd) {
    int dpi = GetDpiForWindow(hwnd);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int pad = Sc(24, dpi), bh = Sc(36, dpi), gap = Sc(10, dpi);
    int y = rc.bottom - pad - bh * 2 - gap;
    int w = rc.right - pad * 2;
    g_aboutLinks = {
        {{pad, y, pad + w, y + bh}, kAuthorForumUrl, L"My profile on Mitmachim", L"הפרופיל שלי במתמחים", true},
        {{pad, y + bh + gap, pad + (w - gap) / 2, y + bh * 2 + gap}, kAuthorGitHubUrl, L"My GitHub", L"הגיטהאב שלי", false},
        {{pad + (w - gap) / 2 + gap, y + bh + gap, pad + w, y + bh * 2 + gap}, kProjectUrl, L"Source code", L"קוד המקור", false},
    };
    if (g_settings.hebrew) {  // mirror the bottom row
        std::swap(g_aboutLinks[1].rc, g_aboutLinks[2].rc);
    }
}

static void PaintAbout(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int dpi = GetDpiForWindow(hwnd);
    SettingsColors col = GetSettingsColors();
    Surface s;
    if (!s.Ensure(rc.right, rc.bottom)) return;
    {
        Gdiplus::Bitmap canvas(rc.right, rc.bottom, rc.right * 4, PixelFormat32bppPARGB, (BYTE*)s.bits);
        Gdiplus::Graphics g(&canvas);
        SetupGraphics(g);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.Clear(ColorA(col.bg, 255));

        // App icon, large.
        int ip = Sc(96, dpi);
        HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, ip, ip, 0);
        if (icon) {
            Gdiplus::Bitmap* bmp = BitmapFromHICON(icon, ip);
            DestroyIcon(icon);
            if (bmp) {
                g.DrawImage(bmp, (float)(rc.right - ip) / 2, (float)Sc(24, dpi), (float)ip, (float)ip);
                delete bmp;
            }
        }
        float y = (float)Sc(24, dpi) + ip + Scf(10, dpi);
        auto centered = [&](const std::wstring& t, float px, bool bold, COLORREF c, int lines = 1) {
            TextOpts o;
            o.px = px;
            o.bold = bold;
            o.lines = lines;
            Gdiplus::RectF r(Scf(20, dpi), y, rc.right - Scf(40, dpi), px * 1.45f * lines);
            DrawText2(g, t, r, c, 255, o);
            y += px * 1.45f * lines + Scf(4, dpi);
        };
        centered(L"DeskNest", Scf(24, dpi), true, col.text);
        centered(std::wstring(Tr(L"Version ", L"גרסה ")) + FF_APP_VERSION, Scf(13, dpi), false, col.sub);
        y += Scf(6, dpi);
        centered(Tr(L"Android-style floating folders for the Windows desktop.", L"תיקיות מרחפות לשולחן העבודה, בסגנון מסך הבית של אנדרואיד."), Scf(14, dpi), false,
                 col.text, 2);
        centered(Tr(L"Made by TOP-SHEBAMITMACHIM", L"פותח על ידי טופ שבמתמחים"), Scf(13, dpi), false, col.sub);

        for (size_t i = 0; i < g_aboutLinks.size(); i++) {
            const AboutLink& l = g_aboutLinks[i];
            Gdiplus::RectF br = RF(l.rc);
            Gdiplus::GraphicsPath bp;
            AddRoundRect(bp, br, Scf(8, dpi));
            bool hover = (int)i == g_aboutHover;
            if (l.primary) {
                Gdiplus::SolidBrush fill(ColorA(col.accent, hover ? 225 : 255));
                g.FillPath(&fill, &bp);
            } else {
                Gdiplus::SolidBrush fill(ColorA(col.card, 255));
                g.FillPath(&fill, &bp);
                if (hover) {
                    Gdiplus::SolidBrush hb(col.dark ? Gdiplus::Color(14, 255, 255, 255) : Gdiplus::Color(10, 0, 0, 0));
                    g.FillPath(&hb, &bp);
                }
                Gdiplus::Pen pen(ColorA(col.line, 255), Scf(1, dpi));
                g.DrawPath(&pen, &bp);
            }
            TextOpts o;
            o.px = Scf(14, dpi);
            o.bold = l.primary;
            o.lines = 1;
            DrawText2(g, Tr(l.en, l.he), br, l.primary ? RGB(255, 255, 255) : col.text, 255, o);
        }
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, s.dc, 0, 0, SRCCOPY);
    s.Destroy();
}

static LRESULT CALLBACK AboutWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
        case WM_SIZE:
            AboutLayout(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintAbout(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp), hover = -1;
            for (size_t i = 0; i < g_aboutLinks.size(); i++)
                if (PointInRect(g_aboutLinks[i].rc, x, y)) hover = (int)i;
            if (hover != g_aboutHover) {
                g_aboutHover = hover;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            SetCursor(LoadCursorW(nullptr, hover >= 0 ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) return TRUE;
            break;
        case WM_MOUSELEAVE:
            g_aboutHover = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            for (auto& l : g_aboutLinks)
                if (PointInRect(l.rc, x, y)) ShellExecuteW(hwnd, L"open", l.url, nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_aboutWnd == hwnd) g_aboutWnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenAboutUi(bool show) {
    if (g_aboutWnd && show) {
        ShowWindow(g_aboutWnd, SW_RESTORE);
        SetForegroundWindow(g_aboutWnd);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = AboutWndProc;
        wc.hInstance = g_module;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kAboutClass;
        wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
        registered = RegisterClassExW(&wc) != 0;
    }
    POINT pt;
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    int dpi = MonitorDpi(mon);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT want = {0, 0, Sc(380, dpi), Sc(440, dpi)};
    AdjustWindowRectExForDpi(&want, style, FALSE, 0, dpi);
    int w = want.right - want.left, h = want.bottom - want.top;
    g_aboutWnd = CreateWindowExW(0, kAboutClass, Tr(L"About DeskNest", L"אודות DeskNest"), style, (mi.rcWork.left + mi.rcWork.right - w) / 2,
                                 (mi.rcWork.top + mi.rcWork.bottom - h) / 2, w, h, nullptr, nullptr, g_module, nullptr);
    if (!g_aboutWnd) return;
    BOOL darkTitle = !WindowsUsesLightTheme();
    DwmSetWindowAttribute(g_aboutWnd, 20, &darkTitle, sizeof(darkTitle));
    if (!show) return;
    ShowWindow(g_aboutWnd, SW_SHOW);
    SetForegroundWindow(g_aboutWnd);
}
#endif

#ifdef FF_STANDALONE
// ---------------------------------------------------------------------------
// Screenshot mode (DESKNEST_SCREENSHOTS=<folder>): renders the folders, an open
// panel and the settings window over <folder>\wallpaper.png into PNG files,
// without showing anything on screen, then exits. For README/forum pictures
// that can't contain anything from the real desktop.
// ---------------------------------------------------------------------------

static bool PngEncoder(CLSID* out) {
    UINT num = 0, size = 0;
    if (Gdiplus::GetImageEncodersSize(&num, &size) != Gdiplus::Ok || !size) return false;
    std::vector<BYTE> buf(size);
    auto* enc = (Gdiplus::ImageCodecInfo*)buf.data();
    if (Gdiplus::GetImageEncoders(num, size, enc) != Gdiplus::Ok) return false;
    for (UINT i = 0; i < num; i++)
        if (wcscmp(enc[i].MimeType, L"image/png") == 0) {
            *out = enc[i].Clsid;
            return true;
        }
    return false;
}

static void SavePng(Gdiplus::Bitmap* bmp, const std::wstring& path) {
    CLSID png;
    if (PngEncoder(&png)) bmp->Save(path.c_str(), &png, nullptr);
}

static void DrawSurface(Gdiplus::Graphics& g, Surface& s, int x, int y) {
    if (!s.bits) return;
    Gdiplus::Bitmap b(s.w, s.h, s.w * 4, PixelFormat32bppPARGB, (BYTE*)s.bits);
    g.DrawImage(&b, (INT)x, (INT)y, (INT)s.w, (INT)s.h);
}

static void RenderScreenshots(const std::wstring& dir) {
    std::unique_ptr<Gdiplus::Bitmap> wall(Gdiplus::Bitmap::FromFile((dir + L"\\wallpaper.png").c_str()));
    if (!wall || wall->GetLastStatus() != Gdiplus::Ok) return;
    int W = (int)wall->GetWidth(), H = (int)wall->GetHeight();
    // Screen position the wallpaper stands for (folders are placed relative to it).
    int ox = 360, oy = 120;
    wchar_t buf[64];
    if (GetEnvironmentVariableW(L"DESKNEST_SHOT_ORIGIN", buf, 64)) swscanf(buf, L"%d,%d", &ox, &oy);

    // 1. Folders on the desktop.
    Gdiplus::Bitmap desk(W, H, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics g(&desk);
        g.DrawImage(wall.get(), 0, 0, W, H);
        for (auto& f : g_folders) {
            TileLayout(f.get());
            TileRender(f.get());
            DrawSurface(g, f->surf, (int)(f->rc.left - ox), (int)(f->rc.top - oy));
        }
    }
    SavePng(&desk, dir + L"\\desktop.png");

    // 2. The first folder, open. Its blur comes from the picture above.
    if (!g_folders.empty()) {
        FFolder* f = g_folders[0].get();
        g_panel.folderId = f->id;
        g_panel.hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW, kPanelClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_module, nullptr);  // never shown
        g_panel.scroll = 0;
        g_panel.hover = g_panel.selected = g_panel.dropIndex = -1;
        g_panel.animating = false;
        PanelComputeGeometry(f);
        g_panel.monitor = {ox, oy, ox + W, oy + H};
        int radius = Sc(g_settings.blurRadius, g_panel.dpi), scale = Clamp(radius / 6, 1, 4);
        int sw = (W + scale - 1) / scale, sh = (H + scale - 1) / scale;
        Gdiplus::Bitmap small(sw, sh, PixelFormat32bppPARGB);
        {
            Gdiplus::Graphics g(&small);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
            g.DrawImage(&desk, 0, 0, sw, sh);
        }
        BlurBitmap(&small, std::max(1, radius / scale));
        g_panel.backdrop.reset(small.Clone(0, 0, sw, sh, PixelFormat32bppPARGB));
        g_panel.backdropScale = scale;
        PanelRenderContent();
        Gdiplus::Bitmap open(W, H, PixelFormat32bppPARGB);
        {
            Gdiplus::Graphics g(&open);
            g.DrawImage(&desk, 0, 0, W, H);
            if (g_panel.content) g.DrawImage(g_panel.content.get(), (INT)(g_panel.rc.left - ox), (INT)(g_panel.rc.top - oy));
        }
        SavePng(&open, dir + L"\\panel.png");
    }

    // 3. Settings and About windows (created, never shown).
    auto shoot = [&](HWND hwnd, void (*paint)(HWND, HDC), const wchar_t* name) {
        if (!hwnd) return;
        RECT rc;
        GetClientRect(hwnd, &rc);
        Surface s;
        if (!s.Ensure(rc.right, rc.bottom)) return;
        paint(hwnd, s.dc);
        for (size_t i = 0; i < (size_t)rc.right * rc.bottom; i++) s.bits[i] |= 0xFF000000;  // opaque
        Gdiplus::Bitmap b(s.w, s.h, s.w * 4, PixelFormat32bppPARGB, (BYTE*)s.bits);
        SavePng(&b, dir + L"\\" + name);
        s.Destroy();
    };
    OpenSettingsUiAt(nullptr, false);
    shoot(g_settingsWnd, PaintSettings, L"settings.png");
    OpenAboutUi(false);
    shoot(g_aboutWnd, PaintAbout, L"about.png");
}
#endif

// ---------------------------------------------------------------------------
// Controller window, foreground tracking, lifecycle
// ---------------------------------------------------------------------------

static void ExitOverlay();

static void HandleForeground(HWND fg) {
    HWND root = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    if (!root) return;
    if (g_overlay && !IsOurWindow(root) && !IsTransientShellSurface(root)) ExitOverlay();
    bool before = g_desktopActive;
    if (IsOurWindow(root) || IsDesktopRoot(root)) {
        g_desktopActive = true;
    } else if (IsTransientShellSurface(root)) {
        return;
    } else {
        g_desktopActive = false;
    }
    if (before != g_desktopActive) UpdateVisibility(true);
    // The desktop host may have changed its z-position (e.g. Win+D raises it
    // above all windows, and leaving "show desktop" drops it back), so re-pin
    // now and once more after the shell has settled.
    PlaceTilesAboveDesktop();
    SetTimer(g_controller, TIMER_REZ, 350, nullptr);
}

static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG, DWORD, DWORD) {
    if (idObject != OBJID_WINDOW || g_quitting) return;
    if (event == EVENT_SYSTEM_FOREGROUND) {
        HandleForeground(hwnd);
    } else if (event == EVENT_SYSTEM_MINIMIZEEND || event == EVENT_SYSTEM_MINIMIZESTART) {
        SetTimer(g_controller, TIMER_REZ, 350, nullptr);
    }
}

static void RelayoutAll() {
    ClosePanel(false);
    for (auto& f : g_folders) {
        TileRefresh(f.get());
        if (f->hwnd) SetWindowPos(f->hwnd, nullptr, f->rc.left, f->rc.top, f->rc.right - f->rc.left, f->rc.bottom - f->rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    PlaceTilesAboveDesktop();
}

static void ApplySettings(bool initial) {
    bool wasHebrew = g_settings.hebrew;
    LoadSettings();
    (void)wasHebrew;
    if (g_settings.resetAll && !g_resetLatch) {
        FFLOG(L"Resetting all folders (resetAll setting)");
        g_resetLatch = true;
        ResetEverything();
    } else if (!g_settings.resetAll && g_resetLatch) {
        g_resetLatch = false;
        MarkDirty();
    }
    ApplyNewFolderSetting();
    RegisterAppHotkey();
    if (!initial) {
        ClearIconCache();
        RelayoutAll();
        UpdateVisibility(true);
        MarkDirty();
    }
}

static void Shutdown();

static void RequestQuit() {
    g_quitting = true;
    if (g_modalDepth > 0) {
        // Unwind modal loops first; we can't destroy windows under them.
        EndMenu();
        EnumThreadWindows(
            g_uiThreadId,
            [](HWND h, LPARAM) -> BOOL {
                if (ClassIs(h, L"#32770")) PostMessageW(h, WM_CLOSE, 0, 0);
                return TRUE;
            },
            0);
        SetTimer(g_controller, TIMER_QUIT_RETRY, 50, nullptr);
        return;
    }
    Shutdown();
}

static void Shutdown() {
    KillTimer(g_controller, TIMER_QUIT_RETRY);
    UnregisterHotKey(g_controller, 1);
    ExitOverlay();
    if (g_backdrop) {
        DestroyWindow(g_backdrop);
        g_backdrop = nullptr;
    }
    StopDesktopWatch();
    g_pendingOps.clear();
#ifdef FF_STANDALONE
    if (g_settingsWnd) DestroyWindow(g_settingsWnd);
    if (g_aboutWnd) DestroyWindow(g_aboutWnd);
#endif
#ifdef FF_STANDALONE
    TrayRemove();
#endif
    DestroyRenameWindow();
    PanelDestroy();
    KillTimer(g_controller, TIMER_SAVE);
    for (auto& f : g_folders) DestroyFolderWindow(f.get());
    SaveData();
    if (g_fgHook) {
        UnhookWinEvent(g_fgHook);
        g_fgHook = nullptr;
    }
    if (g_minHook) {
        UnhookWinEvent(g_minHook);
        g_minHook = nullptr;
    }
    DestroyWindow(g_controller);
    g_controller = nullptr;
    PostQuitMessage(0);
}

static LRESULT CALLBACK ControllerWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
#ifdef FF_STANDALONE
    if (g_taskbarCreatedMsg && msg == g_taskbarCreatedMsg) {
        // Explorer restarted: the tray icon is gone, add it again.
        TrayAdd();
        return 0;
    }
#endif
    switch (msg) {
        case WM_TIMER:
            switch (wp) {
                case TIMER_SAVE:
                    KillTimer(hwnd, TIMER_SAVE);
                    SaveData();
                    return 0;
                case TIMER_REZ:
                    KillTimer(hwnd, TIMER_REZ);
                    PlaceTilesAboveDesktop();
                    return 0;
                case TIMER_DISPLAY:
                    KillTimer(hwnd, TIMER_DISPLAY);
                    ClearIconCache();
                    RelayoutAll();
                    return 0;
                case TIMER_QUIT_RETRY:
                    if (g_modalDepth == 0) Shutdown();
                    return 0;
                case TIMER_TILE_FADE:
                    TileFadeStep();
                    return 0;
                case TIMER_PANEL_ANIM:
                    PanelAnimStep();
                    return 0;
#ifdef FF_STANDALONE
                case TIMER_UPDATE:
                    SetTimer(hwnd, TIMER_UPDATE, 6 * 60 * 60 * 1000, nullptr);  // next check in 6 hours
                    if (g_settings.autoUpdate) StartUpdateCheck(false);
                    return 0;
#endif
            }
            break;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            SetTimer(hwnd, TIMER_DISPLAY, 300, nullptr);
            return 0;
        case WM_SETTINGCHANGE:
            // Windows switched between dark and light mode.
            if (lp && !wcscmp((const wchar_t*)lp, L"ImmersiveColorSet") && g_settings.theme == L"auto") PostMessageW(hwnd, WM_APP_SETTINGS, 0, 0);
            if (wp == SPI_SETWORKAREA || wp == SPI_SETNONCLIENTMETRICS) SetTimer(hwnd, TIMER_DISPLAY, 300, nullptr);
            break;
        case WM_APP_SETTINGS:
#ifdef FF_STANDALONE
            if (GetTickCount() - g_settingsWriteTick < 1500) return 0;  // our own write
            LoadSettingsFile();
#endif
            if (!g_quitting) ApplySettings(false);
            return 0;
        case WM_APP_QUIT:
            RequestQuit();
            return 0;
        case WM_APP_FILEOP: {
            // Run every queued drop (moves/copies/shortcuts).
            auto ops = std::move(g_pendingOps);
            g_pendingOps.clear();
            for (auto& op : ops)
                if (!g_quitting) RunPendingOp(*op, g_panel.hwnd ? g_panel.hwnd : hwnd);
            return 0;
        }
        case WM_APP_NEWFOLDER_AT: {
            POINT pt = {(int)(INT_PTR)wp, (int)(INT_PTR)lp};
            if (!g_quitting) NewFolderWithRename(pt);
            return 0;
        }
        case WM_APP_SHELLNOTIFY:
            if (!g_quitting) OnShellNotify(wp, lp);
            return 0;
#ifdef FF_STANDALONE
        case WM_APP_UPDATE_RESULT:
            if (!g_quitting) OnUpdateResult((UpdateResult*)lp);
            else delete (UpdateResult*)lp;
            return 0;
        case WM_APP_TRAY:
            switch (LOWORD(lp)) {
                case WM_LBUTTONUP:
                case WM_RBUTTONUP:
                case WM_CONTEXTMENU:
                    if (!g_quitting) ShowTrayMenu();
                    break;
            }
            return 0;
#endif
#ifdef FF_STANDALONE
        case WM_COPYDATA: {
            // Test-only commands (standalone build): "import <id> <path>",
            // "remove <id> <index>", "delete <id>", "dump".
            if (!GetEnvironmentVariableW(L"FF_TEST_COMMANDS", nullptr, 0)) break;
            auto* cds = (COPYDATASTRUCT*)lp;
            std::wstring cmd((const wchar_t*)cds->lpData, cds->cbData / sizeof(wchar_t));
            while (!cmd.empty() && !cmd.back()) cmd.pop_back();
            FFLOG(L"TEST %ls", cmd.c_str());
            int id = 0, n = 0;
            wchar_t path[MAX_PATH * 2] = {};
            if (swscanf(cmd.c_str(), L"import %d %[^\n]", &id, path) == 2) {
                if (FindFolder(id)) {
                    PendingOp op;
                    op.folderId = id;
                    op.items.push_back(OpItemFromPath(path, ChooseKind(path, 0)));
                    RunPendingOp(op, hwnd);
                }
            } else if (swscanf(cmd.c_str(), L"remove %d %d", &id, &n) == 2) {
                RemoveItem(FindFolder(id), n);
            } else if (swscanf(cmd.c_str(), L"delete %d", &id) == 1) {
                if (FFolder* f = FindFolder(id)) FFLOG(L"TEST delete -> %d", DeleteFolder(f));
            } else if (cmd == L"cancel-rename") {
                FinishRename(false);
            }
            for (auto& f : g_folders) {
                FFLOG(L"TEST folder %d '%ls' dir=%ls items=%u", f->id, f->name.c_str(), FolderDir(f.get()).c_str(), (unsigned)f->items.size());
                for (auto& it : f->items) FFLOG(L"TEST   %ls", it.path.c_str());
            }
            return TRUE;
        }
#endif
        case WM_HOTKEY:
            if (wp == 1 && !g_quitting) {
                if (g_overlay)
                    ExitOverlay();
                else
                    EnterOverlay();
            }
            return 0;
        case WM_APP_EXIT_OVERLAY:
            if (g_overlay) {
                ClosePanel(false);
                ExitOverlay();
            }
            return 0;
        case WM_APP_MERGE:
            if (!g_quitting) MergeFolders((int)wp, (int)lp);
            return 0;
        case WM_APP_CHECKFG: {
            HWND fg = GetForegroundWindow();
            if (g_panel.hwnd && !IsOurWindow(fg)) ClosePanel(true);
            return 0;
        }
        case WM_APP_RENAME_DONE: {
            bool hadFocus = g_rename.edit && GetForegroundWindow() == g_rename.edit;
            DestroyRenameWindow();
            if (g_panel.hwnd) {
                if (hadFocus || IsOurWindow(GetForegroundWindow()))
                    SetForegroundWindow(g_panel.hwnd);
                else
                    ClosePanel(true);
            }
            return 0;
        }
        case WM_QUERYENDSESSION:
            return TRUE;
        case WM_ENDSESSION:
            if (wp) SaveData();
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool RegisterClasses() {
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.hInstance = g_module;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);

    wc.lpfnWndProc = ControllerWndProc;
    wc.lpszClassName = kControllerClass;
    if (!RegisterClassExW(&wc)) return false;

    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = TileWndProc;
    wc.lpszClassName = kTileClass;
    if (!RegisterClassExW(&wc)) return false;

    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = PanelWndProc;
    wc.lpszClassName = kPanelClass;
    if (!RegisterClassExW(&wc)) return false;

    wc.style = 0;
    wc.lpfnWndProc = BackdropWndProc;
    wc.lpszClassName = kBackdropClass;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (!RegisterClassExW(&wc)) return false;
    wc.hbrBackground = nullptr;
    return true;
}

static void UnregisterClasses() {
    UnregisterClassW(kTileClass, g_module);
    UnregisterClassW(kPanelClass, g_module);
    UnregisterClassW(kControllerClass, g_module);
    UnregisterClassW(kBackdropClass, g_module);
    FreeSwatches();
}

static DWORD WINAPI UiThreadProc(LPVOID) {
    g_uiThreadId = GetCurrentThreadId();
#ifdef FF_STANDALONE
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
#endif
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT oleHr = OleInitialize(nullptr);
    Gdiplus::GdiplusStartupInput gsi;
    bool gdip = Gdiplus::GdiplusStartup(&g_gdipToken, &gsi, nullptr) == Gdiplus::Ok;

    // One instance per session, even if several explorer.exe processes exist.
    wchar_t mutexName[64];
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    // Shared by the Windhawk mod and the standalone app: never both at once.
    swprintf(mutexName, _countof(mutexName), L"Local\\FloatingFolders.%u", session);
    g_instanceMutex = CreateMutexW(nullptr, TRUE, mutexName);
    bool duplicate = g_instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS;

    if (!gdip || duplicate || !RegisterClasses()) {
        FFLOG(L"UI init failed (gdip=%d duplicate=%d)", gdip, duplicate);
        UnregisterClasses();
        if (g_instanceMutex) {
            if (!duplicate) ReleaseMutex(g_instanceMutex);
            CloseHandle(g_instanceMutex);
            g_instanceMutex = nullptr;
        }
        if (gdip) Gdiplus::GdiplusShutdown(g_gdipToken);
        if (SUCCEEDED(oleHr)) OleUninitialize();
        SetEvent(g_uiReady);
        return 0;
    }

    g_controller = CreateWindowExW(WS_EX_TOOLWINDOW, kControllerClass, L"Floating Folders", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, g_module, nullptr);
    CoCreateInstance(kCLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, kIID_IDropTargetHelper, (void**)&g_dropHelper);

    std::wstring dir = DataDirectory();
    if (!dir.empty()) {
        SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        g_dataPath = dir + L"\\folders.json";
    }
#ifdef FF_STANDALONE
    g_settingsPath = dir + L"\\settings.json";
    LoadSettingsFile();
    if (GetFileAttributesW(g_dataPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        // Coming from the Windhawk version: take its folders over.
        wchar_t pd[MAX_PATH];
        if (ExpandEnvironmentStringsW(L"%ProgramData%\\Windhawk\\Engine\\ModsWritable\\mod-storage\\local@floating-folders\\folders.json", pd, MAX_PATH) &&
            CopyFileW(pd, g_dataPath.c_str(), TRUE))
            FFLOG(L"Imported folders from the Windhawk mod");
    }
#endif
    LoadSettings();
    InitStorePaths();
    SHCreateDirectoryExW(nullptr, g_storeRoot.c_str(), nullptr);
    bool firstRun = GetFileAttributesW(g_dataPath.c_str()) == INVALID_FILE_ATTRIBUTES;
    if (!LoadData()) {
        // Keep the unreadable file for the user instead of overwriting it.
        SYSTEMTIME st;
        GetLocalTime(&st);
        wchar_t suffix[64];
        swprintf(suffix, _countof(suffix), L".corrupt-%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        MoveFileExW(g_dataPath.c_str(), (g_dataPath + suffix).c_str(), MOVEFILE_REPLACE_EXISTING);
        FFLOG(L"folders.json couldn't be parsed; moved aside");
        firstRun = true;
    }
    FFLOG(L"Data file: %ls (%u folders)", g_dataPath.c_str(), (unsigned)g_folders.size());

    HWND fg = GetForegroundWindow();
    HWND root = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    g_desktopActive = !root || IsDesktopRoot(root) || IsTransientShellSurface(root);

    FixMovedStorePaths();
    for (auto& f : g_folders) {
        SyncFolderWithDir(f.get());
        CreateFolderWindow(f.get());
    }
    ApplySettings(true);
#ifdef FF_STANDALONE
    {
        wchar_t shotDir[MAX_PATH];
        if (GetEnvironmentVariableW(L"DESKNEST_SCREENSHOTS", shotDir, MAX_PATH)) {
            RenderScreenshots(shotDir);  // pictures only: nothing shown, nothing saved
            ExitProcess(0);
        }
    }
#endif
    RegisterShellNew();
    StartDesktopWatch();
#ifdef FF_STANDALONE
    g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(g_controller, g_taskbarCreatedMsg, MSGFLT_ALLOW, nullptr);
    TrayAdd();
    AnnounceUpdateIfAny();
    if (g_startWithNewFolder) {
        POINT pt;
        GetCursorPos(&pt);
        PostMessageW(g_controller, WM_APP_NEWFOLDER_AT, (WPARAM)(INT_PTR)pt.x, (LPARAM)(INT_PTR)pt.y);
    }
    SetTimer(g_controller, TIMER_UPDATE, 60 * 1000, nullptr);  // first check a minute after start
#endif
    if (firstRun && g_folders.empty()) {
        auto fp = NewFolderData(Str(S_DefaultName));
        DefaultPosition(fp.get(), 0);
        AddFolder(std::move(fp));
    }
    UpdateVisibility(false);

    g_fgHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    g_minHook = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    SetEvent(g_uiReady);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
#ifdef FF_STANDALONE
        if (g_settingsWnd && IsDialogMessageW(g_settingsWnd, &msg)) continue;
#endif
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // Teardown (windows are already destroyed by Shutdown()).
    if (g_controller) DestroyWindow(g_controller);
    g_controller = nullptr;
    g_folders.clear();
    ClearIconCache();
    SafeRelease(g_dropHelper);
    UnregisterClasses();
    Gdiplus::GdiplusShutdown(g_gdipToken);
    if (g_instanceMutex) {
        ReleaseMutex(g_instanceMutex);
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
    }
    if (SUCCEEDED(oleHr)) OleUninitialize();
    return 0;
}

static void StartUiOnce() {
    bool expected = false;
    if (!g_uiStarted.compare_exchange_strong(expected, true)) return;
    g_uiReady = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_uiThread = CreateThread(nullptr, 0, UiThreadProc, nullptr, 0, nullptr);
    if (!g_uiThread) FFLOG(L"CreateThread failed (%u)", GetLastError());
}

static void StopUi() {
    if (!g_uiThread) return;
    WaitForSingleObject(g_uiReady, INFINITE);
    if (g_controller) PostMessageW(g_controller, WM_APP_QUIT, 0, 0);
    WaitForSingleObject(g_uiThread, INFINITE);
    UnregisterShellNew();
    CloseHandle(g_uiThread);
    g_uiThread = nullptr;
    CloseHandle(g_uiReady);
    g_uiReady = nullptr;
}

// ---------------------------------------------------------------------------
// Explorer integration: start once this process owns the desktop (Progman)
// ---------------------------------------------------------------------------

#ifndef FF_STANDALONE
using CreateWindowExW_t = decltype(&CreateWindowExW);
static CreateWindowExW_t CreateWindowExW_Original;

static HWND WINAPI CreateWindowExW_Hook(DWORD exStyle, LPCWSTR className, LPCWSTR windowName, DWORD style, int x, int y, int width, int height, HWND parent,
                                        HMENU menu, HINSTANCE instance, LPVOID param) {
    HWND hwnd = CreateWindowExW_Original(exStyle, className, windowName, style, x, y, width, height, parent, menu, instance, param);
    if (hwnd && !parent && !g_uiStarted.load(std::memory_order_relaxed) && ClassIs(hwnd, L"Progman")) {
        FFLOG(L"Progman created in this process; starting");
        StartUiOnce();
    }
    return hwnd;
}


// The classic desktop context menu (Windows 10, "Show more options" on
// Windows 11, or with a classic-menu mod) is shown by SHELLDLL_DefView through
// TrackPopupMenu(Ex) on the desktop thread. Add "New floating folder" on top
// when it's the background menu (no icon selected).
static const UINT kDesktopMenuCmd = 0xEF31;

static bool IsDesktopBackgroundMenuOwner(HWND hwnd) {
    if (!hwnd || !g_controller || !g_uiStarted.load()) return false;
    HWND defView = nullptr;
    for (HWND h = hwnd; h; h = GetParent(h)) {
        if (ClassIs(h, L"SHELLDLL_DefView")) {
            defView = h;
            break;
        }
    }
    if (!defView) return false;
    HWND root = GetAncestor(defView, GA_ROOT);
    if (!root || !IsDesktopRoot(root)) return false;
    HWND list = FindWindowExW(defView, nullptr, L"SysListView32", nullptr);
    if (list && SendMessageW(list, LVM_GETSELECTEDCOUNT, 0, 0) > 0) return false;  // an icon's menu
    return true;
}

template <typename Call>
static BOOL WithDesktopMenuItem(HMENU menu, UINT flags, int x, int y, HWND hwnd, Call call) {
    if (!menu || !IsDesktopBackgroundMenuOwner(hwnd) || GetMenuState(menu, kDesktopMenuCmd, MF_BYCOMMAND) != (UINT)-1) return call(flags);
    InsertMenuW(menu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
    InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, kDesktopMenuCmd, Str(S_NewFolder));
    BOOL r = call(flags | TPM_RETURNCMD);
    DeleteMenu(menu, kDesktopMenuCmd, MF_BYCOMMAND);
    DeleteMenu(menu, 0, MF_BYPOSITION);  // our separator
    if ((UINT)r == kDesktopMenuCmd) {
        PostMessageW(g_controller, WM_APP_NEWFOLDER_AT, (WPARAM)(INT_PTR)x, (LPARAM)(INT_PTR)y);
        return (flags & TPM_RETURNCMD) ? 0 : TRUE;
    }
    if (flags & TPM_RETURNCMD) return r;
    // The caller expected a WM_COMMAND instead of a return value.
    if (r) PostMessageW(hwnd, WM_COMMAND, (WPARAM)(UINT)r, 0);
    return r != 0;
}

using TrackPopupMenuEx_t = BOOL(WINAPI*)(HMENU, UINT, int, int, HWND, LPTPMPARAMS);
using TrackPopupMenu_t = BOOL(WINAPI*)(HMENU, UINT, int, int, int, HWND, const RECT*);
static TrackPopupMenuEx_t TrackPopupMenuEx_Original;
static TrackPopupMenu_t TrackPopupMenu_Original;

static BOOL WINAPI TrackPopupMenuEx_Hook(HMENU menu, UINT flags, int x, int y, HWND hwnd, LPTPMPARAMS params) {
    return WithDesktopMenuItem(menu, flags, x, y, hwnd, [&](UINT f) { return TrackPopupMenuEx_Original(menu, f, x, y, hwnd, params); });
}

static BOOL WINAPI TrackPopupMenu_Hook(HMENU menu, UINT flags, int x, int y, int reserved, HWND hwnd, const RECT* rect) {
    return WithDesktopMenuItem(menu, flags, x, y, hwnd, [&](UINT f) { return TrackPopupMenu_Original(menu, f, x, y, reserved, hwnd, rect); });
}

static bool ProgmanIsOurs(bool* exists) {
    HWND progman = FindWindowW(L"Progman", nullptr);
    *exists = progman != nullptr;
    DWORD pid = 0;
    if (progman) GetWindowThreadProcessId(progman, &pid);
    return progman && pid == GetCurrentProcessId();
}
#endif

static HMODULE ModuleFromAddress(const void* addr) {
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)addr, &m);
    return m;
}

BOOL Wh_ModInit() {
    FFLOG(L"Init");
    g_module = ModuleFromAddress((const void*)&Wh_ModInit);
#ifdef FF_STANDALONE
    StartUiOnce();
#else
    Wh_SetFunctionHook((void*)TrackPopupMenuEx, (void*)TrackPopupMenuEx_Hook, (void**)&TrackPopupMenuEx_Original);
    Wh_SetFunctionHook((void*)TrackPopupMenu, (void*)TrackPopupMenu_Hook, (void**)&TrackPopupMenu_Original);
    bool exists = false;
    if (ProgmanIsOurs(&exists)) {
        // The mod was enabled while Explorer was already running.
        StartUiOnce();
    } else if (!exists) {
        // Explorer is starting (or restarting): wait for this process to
        // create the desktop window. Other explorer.exe processes (separate
        // folder-window processes) never create it and stay idle.
        Wh_SetFunctionHook((void*)CreateWindowExW, (void*)CreateWindowExW_Hook, (void**)&CreateWindowExW_Original);
    } else {
        FFLOG(L"Not the shell process; idle");
    }
#endif
    return TRUE;
}

void Wh_ModUninit() {
    FFLOG(L"Uninit");
    StopUi();
}

void Wh_ModSettingsChanged() {
    FFLOG(L"Settings changed");
    if (g_uiThread && g_uiReady && WaitForSingleObject(g_uiReady, 5000) == WAIT_OBJECT_0 && g_controller) PostMessageW(g_controller, WM_APP_SETTINGS, 0, 0);
}
