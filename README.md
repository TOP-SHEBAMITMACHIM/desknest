# Floating Folders — Windhawk mod

Android-launcher style folders on the Windows desktop, implemented as a real
Windhawk mod that runs inside `explorer.exe` (C++, Win32, GDI+, OLE drag & drop).
No WPF, no Electron, no helper process.

תיקיות מרחפות בסגנון Android לשולחן העבודה של Windows, כמוד Windhawk שרץ בתוך
Explorer. הוראות התקנה בעברית בסוף הקובץ.

## Files

| File | What it is |
|---|---|
| `floating-folders.wh.cpp` | The complete mod (metadata, readme, settings schema, code). Same content is published as `mod.wh.cpp`. |
| `test/test_host.cpp` | Builds the same source as a standalone EXE for testing without injecting into Explorer. |
| `.github/workflows/build.yml` | CI: downloads the official Windhawk installer, extracts its clang toolchain, compiles the mod with the exact flags Windhawk uses, and builds the test EXE. |

## Install (import into Windhawk)

1. Install Windhawk from https://windhawk.net.
2. Windhawk → **Create a new mod** (or *Explore* → the `…` menu → *Create a new mod*).
3. Replace the whole editor contents with `floating-folders.wh.cpp`.
4. Click **Compile Mod** (Ctrl+B), then **Exit editing mode**. The mod is enabled and
   Explorer picks it up immediately; no restart needed.
5. Settings: Windhawk → *Floating Folders* → **Settings**.

To remove it, disable or delete the mod in Windhawk. All windows, hooks and the
UI thread are torn down on unload; the data file is kept in the mod's storage
folder (Windhawk deletes that folder when the mod is deleted).

## Compile outside Windhawk (CI / manual)

The mod is compiled with Windhawk's own toolchain (llvm-mingw, x86-64):

```
clang++ -std=c++23 -O2 -ffp-exception-behavior=maytrap -mguard=cf-nochecks -shared -s ^
  -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -D_WIN32_IE=0x0A00 -DNTDDI_VERSION=0x0A000008 ^
  -D__USE_MINGW_ANSI_STDIO=0 -DWH_MOD -DWH_MOD_ID=L"floating-folders" -DWH_MOD_VERSION=L"1.0.0" ^
  <Windhawk>\Engine\<ver>\64\windhawk.lib -x c++ floating-folders.wh.cpp -include windhawk_api.h ^
  -target x86_64-w64-mingw32 -Wl,--export-all-symbols -o floating-folders.dll ^
  -lole32 -loleaut32 -luuid -lgdiplus -lshell32 -lshlwapi -lshcore -lgdi32 -luser32 -lmsimg32
```

`.github/workflows/build.yml` does exactly this on every push and publishes the
DLL, the test EXE and the source to the `ci-latest` release.

## Standalone test build

`FloatingFoldersTest.exe` (from the `ci-latest` release) runs the same code in
its own process. It shows the folders on the real desktop but injects nothing.
Settings come from the schema defaults, overridable by environment variables
named `FF_<setting>` (dots become underscores), e.g.
`FF_visibilityMode=desktopLayer`, `FF_appearance_blurRadius=10`. Data goes to
`%LOCALAPPDATA%\FloatingFoldersTest\folders.json`. Exit it from a folder's
right-click menu (*Exit test host*).

## Architecture

**Where the windows live.** Explorer draws the desktop in a top-level window
(`Progman`, or a `WorkerW` on older builds once the wallpaper worker exists)
that hosts `SHELLDLL_DefView` → `SysListView32` (the icons). The mod does not
reparent into that window or subclass the list view (that would fight Explorer's
own painting, break on every Windows build change, and prevent per-pixel alpha).
Instead every folder is its own top-level layered tool window owned by the mod's
UI thread, pinned in the z-order **directly above the desktop host** and below
every normal window:

* `ZInsertAfter()` finds the window just above the desktop host and inserts the
  folders after it (`SetWindowPos`), skipping the mod's own windows.
* `WM_WINDOWPOSCHANGING` refuses z-order changes the mod didn't make, and the
  windows are `WS_EX_NOACTIVATE`, so clicking a folder never brings it to front.
* `WS_EX_TOOLWINDOW` keeps them out of the taskbar, Alt+Tab and Task View.
* Desktop icons, the taskbar and Explorer's own windows are never modified.

**When they are shown** (no polling). An out-of-context WinEvent hook on
`EVENT_SYSTEM_FOREGROUND` (plus minimize start/end) drives everything:

* *desktopFocused* (default): the folders are visible only while the active
  window is the desktop (`Progman`/`WorkerW`) or one of the mod's own windows.
  Activating any other app hides them (with a fade). Transient shell surfaces
  (taskbar, Start, Alt+Tab, tray overflow, menus) don't change the state.
* *desktopLayer*: always shown, like desktop icons, so other windows cover them.
* On every foreground change the folders are re-pinned above the desktop host,
  which handles Win+D / "show desktop" (the host is raised above all windows)
  and leaving it again. A single 350 ms one-shot timer re-pins once more after
  the shell settles.

**Starting inside Explorer.** Windhawk loads the mod into every `explorer.exe`.
The UI starts only in the process that owns `Progman`:

* If `Progman` already exists and belongs to this process (the mod was enabled
  while Explorer runs), start right away.
* If it doesn't exist yet (Explorer is starting or restarting), a
  `CreateWindowExW` hook waits for this process to create it. That is the only
  function hook in the mod.
* Other Explorer processes (separate folder-window processes) stay idle.
* A per-session named mutex prevents duplicate UI instances.

**Threading and teardown.** All UI runs on one dedicated STA thread
(OLE + GDI+ initialised there, per-monitor-v2 DPI aware). `Wh_ModUninit` posts
a quit request and waits for the thread to exit. If a modal loop is running
(menu, message box, file dialog, drag & drop) it's cancelled first (`EndMenu`,
`WM_CLOSE` to dialogs, `DRAGDROP_S_CANCEL`), then windows are destroyed, drop
targets revoked, the WinEvent hooks removed, the data saved, the window classes
unregistered and GDI+/OLE shut down. Nothing of the mod runs after
`Wh_ModUninit` returns.

**Rendering.** GDI+ into 32-bit premultiplied DIBs, shown with
`UpdateLayeredWindow` (per-pixel alpha, anti-aliased rounded corners, soft
shadows, opacity). The panel's blur is real: when the panel opens, the monitor
is captured (before the panel is visible), downscaled, blurred with a 3-pass
box blur (≈ gaussian, adjustable radius), and drawn behind the panel and tinted
with the background color. Open/close animations scale the panel from/to the
folder bubble. DPI is taken from the monitor under each folder; positions are
stored in physical virtual-screen pixels and clamped to the nearest monitor's
work area when displayed (the stored position is kept, so a folder returns when
its monitor is reconnected). `WM_DISPLAYCHANGE`/work-area changes trigger a
relayout.

**Items.** Items are references, stored as desktop-absolute shell parsing names
(file paths, `::{CLSID}` items, `shell:AppsFolder\…` apps). Drag in: any shell
data object (Explorer, desktop, Start) via `SHCreateShellItemArrayFromDataObject`;
the drop effect is *link*, so the source file is never moved or deleted. Drag
out: the item's real shell data object (`BHID_DataObject`) with preferred effect
*link* (drop on the desktop/Explorer → shortcut). Dragging between folders and
reordering inside a panel are handled by the mod's own drop targets. Launching
uses `ShellExecuteEx` with the item's PIDL (also *Run as administrator*, *Open
file location*, *Properties*). Icons come from `IShellItemImageFactory` and are
cached per size.

**Data.** `folders.json` (UTF-8) in Windhawk's mod storage folder
(`Wh_GetModStoragePath`, falling back to `%LOCALAPPDATA%\FloatingFolders`).
Saved 400 ms after the last change (one-shot timer), on shutdown and on
`WM_ENDSESSION`, written to a temp file and atomically replaced. A file that
can't be parsed is moved aside (`folders.json.corrupt-<time>`), never silently
overwritten. Stored: names, positions, sizes, panel sizes, icons, lock state,
items and their order, plus a snapshot of the appearance settings.

## Settings (Windhawk)

Windhawk's settings page is a fixed schema, it can't host buttons or a live
list. So:

* **Enable/disable** – `enabled` (hides everything without unloading).
* **Create folders** – `newFolders`: every name in the list that doesn't exist
  yet is created.
* **Manage folders** – right-click a folder on the desktop: open, rename,
  change icon/image, size, lock position, add files/folder, duplicate, delete,
  new folder.
* **Appearance** – opacity, blur radius, background/text color, icon size, icon
  spacing, corner radius, default folder size, shadows, animations + duration,
  labels.
* **Behavior** – visibility mode, single/double click to open a folder and to
  launch an item, close after launch, remove item when dragged out, language
  (auto/English/Hebrew).
* **Reset** – `resetAll`: turning it on deletes all folders once (then turn it
  off).

## What was tested, and how

Compiled on GitHub Actions with the toolchain from the official Windhawk 1.7.3
offline installer and Windhawk's exact compile flags: no errors, no warnings
with `-Wall -Wextra`.

Tested live on Windows 11 (Hebrew UI, 125% scaling) with the standalone test
build (same source, no Explorer injection):

* folder hidden while another app is active, shown after Win+D (desktopFocused)
* double-click opens the panel (blur, rounded corners, shadow, RTL layout)
* drag & drop of 4 files/shortcuts from Explorer onto the folder → saved to JSON
* reorder inside the panel by dragging → order saved
* double-click on an item launches it; the panel closes afterwards
* clicking outside the panel closes it
* moving the folder by dragging; context menu (Hebrew, RTL)
* rename via the menu; size via the menu (Extra large → 3×3 preview)
* restart of the host → all folders, names, items and order restored

**Not yet tested inside Explorer itself** (requires Windhawk on the machine):
the `Progman` detection / `CreateWindowExW` hook path, Explorer restart,
unload while a menu is open, multi-monitor hot-plug and DPI changes, Windows 10.
These code paths compile and are reviewed, but please treat them as unverified
until run under Windhawk.

## Known limitations

* The panel blur is a snapshot taken when the panel opens; an animated
  wallpaper behind it isn't live-blurred. Folder bubbles use a tint, not blur.
  (System Acrylic/Mica can't be combined with per-pixel-alpha layered windows
  or custom corner radii, which is why the mod renders its own blur.)
* In the default *desktopFocused* mode the folders are hidden while an Explorer
  window is active, so drag files in from the desktop, use *Add files…*, or
  switch to *desktopLayer* mode to drag from Explorer windows.
* Virtual desktops: windows of the shell process may show on all desktops;
  not tested.

---

## התקנה בעברית

1. התקן את Windhawk מ-https://windhawk.net.
2. ב-Windhawk: **Create a new mod**.
3. החלף את כל התוכן בעורך בתוכן של `floating-folders.wh.cpp`.
4. לחץ **Compile Mod** ואז **Exit editing mode**. המוד פועל מיד, בלי להפעיל מחדש.
5. ההגדרות: Windhawk ← Floating Folders ← Settings.

שימוש: גרור קבצים/קיצורי דרך על בועת תיקייה, לחיצה כפולה פותחת את החלונית,
לחיצה ימנית על התיקייה פותחת את התפריט (שינוי שם, סמל, גודל, נעילה, שכפול,
מחיקה, תיקייה חדשה). הנתונים נשמרים ב-`folders.json` בתיקיית האחסון של המוד.
