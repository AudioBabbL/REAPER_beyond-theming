REAPER UI Helper (Current Status)
*Windows only*

NOTE: Populated .\REAPER_SDK and .\WDL folders are expected in root folder.

What it can do now
- Adds menu entry: Extensions > Beyond Theming > UI Helper.
- Opens a helper window that lists visible REAPER process windows (title, class, HWND).
- Highlights selected window with a persistent 5px pink overlay border.
- Double-clicking a list item opens a Style Inspector window.
- Inspector shows best-effort style diagnostics (styles, class brush, system/DWM colors, font, geometry, button child info).
- Inspector supports temporary preview colors (session only):
  - Window BG/Text
  - Button BG/Text
  - Edit BG/Text
  - List BG/Text
- Preview can be applied and cleared per selected target window.

NEXT STEPS (WDL for persistence)
- Use WDL file/string helpers (WDL/filewrite.h, WDL/fileread.h, WDL/wdlstring.h) to save/load profiles.
- Store profiles by stable window signature (class + owner class + normalized title pattern).
- Serialize color sets in a small text config (WDL/lineparse.h) or JSON (WDL/jsonparse.h).
- On extension load: read profiles and keep them in memory.
- On window list/selection: auto-match signature and offer "Apply Saved Style".
- Add explicit actions: Save Profile, Update Profile, Delete Profile, Export/Import.
