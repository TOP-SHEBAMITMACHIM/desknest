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

## Install — one click

Download **`FloatingFoldersSetup.exe`** from the `ci-latest` release and run it
(one UAC prompt). It:

1. installs Windhawk silently if it isn't installed (official offline installer
   from GitHub, `/S`);
2. registers the precompiled mod with the Windhawk engine (DLL in
   `%ProgramData%\Windhawk\Engine\Mods4`, config and default settings in
   `HKLM\SOFTWARE\Windhawk\Engine\Mods\local@floating-folders`, source in
   `%ProgramData%\Windhawk\ModsSource`, so it also appears in Windhawk);
3. the engine notices the new registration and loads the mod into Explorer
   immediately. No restart, no Windhawk UI needed.

Uninstall from *Settings → Apps* ("Floating Folders (Windhawk mod)"). Your
files in `%USERPROFILE%\Floating Folders` are never deleted by the uninstaller.

## Install manually (import into Windhawk)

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

* *desktopLayer* (default): anchored to the desktop like its icons: always
  there, covered by normal windows, brought up with the desktop on Win+D.
* *desktopFocused*: the folders are visible only while the active
  window is the desktop (`Progman`/`WorkerW`) or one of the mod's own windows.
  Activating any other app hides them (with a fade). Transient shell surfaces
  (taskbar, Start, Alt+Tab, tray overflow, menus) don't change the state.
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

**Items are real files.** Every floating folder is a real directory,
`%USERPROFILE%\Floating Folders\<id>`. Dropping a file or shortcut from the
desktop **moves it** into the folder (no extra shortcut is created), like an
Android home-screen folder. Other sources follow Explorer's rules: same drive →
move, other drive → copy, programs (`.exe`) and Start-menu apps → a shortcut;
Ctrl = copy, Alt = shortcut, Shift = move. The move is done with
`IFileOperation` (progress, conflict renaming, UAC, Ctrl+Z undo) after the drop
returns, reported to the source as an optimized move so the source never
deletes anything. Dragging an item out to the desktop or Explorer moves it back
out; *Move to desktop* in the item menu does the same; deleting a floating
folder moves all its files back to the desktop first (the folder is kept if
that fails). Files added to the directory from outside show up in the folder.
Reordering inside a panel and moving between floating folders are handled by
the mod's own drop targets.

**Desktop right-click menu.** *New ▸ Floating folder* is added to the desktop
menu on Windows 10 and 11 (including the compact Windows 11 menu) through a
`ShellNew` file type: the mod watches the desktop (`SHChangeNotifyRegister`),
deletes the empty `.ffolder` file Explorer creates and puts a new floating
folder there, ready to rename. In the classic menu (Windows 10, *Show more
options* on Windows 11) the mod also adds **New floating folder** at the top of
the background menu by hooking `TrackPopupMenu(Ex)` for the desktop's
`SHELLDLL_DefView` only. Both are removed when the mod is unloaded. Launching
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

Version 1.1 (this version):

* Installer, on a clean GitHub Windows runner: downloads and silently installs
  Windhawk, registers the mod (DLL, source, all default settings), uninstall
  removes the registration. Runs on every push.
* Real-file storage, with the test build on Windows 11 and a real file on the
  desktop: adding it moves it into the folder, *Move to desktop* moves it back,
  deleting the floating folder returns its files to the desktop and removes the
  storage directory.
* *New ▸ Floating folder*: creating the `.ffolder` file on the desktop makes
  the mod delete it and create a floating folder at the cursor with the rename
  box open.

Not yet run inside Explorer: the classic-menu hook and the drag-from-desktop
drop handler itself (the move it triggers is the tested code path above).

Version 1.0:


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
