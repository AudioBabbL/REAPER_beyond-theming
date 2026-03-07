REAPER UI Helper (Current Status)
*Windows only* [tested on win 10 22H2 only]

NOTE: Populated .\REAPER_SDK and .\WDL folders are expected in root folder.

What it can do now
- Adds menu entry: Extensions > Beyond Theming > UI Helper.
- Opens a helper window that lists visible REAPER process windows (title, class, HWND).
- Highlights selected window with a persistent 5px pink overlay border.
- Double-clicking a list item opens a Style Inspector window.
- Inspector report includes:
  - Top-level window details (styles, geometry, font, class/DWM/system color hints)
  - Button children summary
  - Detailed child control list (HWND, control ID, class, role, text, styles, font)
  - PaintHints and ColorRoute fields to show likely paint/theming path per control
  - Targetable Color Groups summary for practical channel mapping
- Inspector supports temporary preview colors (session only):
  - Window BG/Text
  - Button BG/Text
  - Edit BG/Text
  - List BG/Text
  - Static Text
  - Check/Radio Text
  - Group Box Text
- Preview can be applied and cleared per selected target window.
- Pane-specific targeting is implemented for complex dialogs (ex: REAPER Preferences):
  - Left navigation pane (SysTreeView32) recolored via common-control messages.
  - Nested child dialog panes (#32770 hosts) are previewed recursively.
- Windows theme helpers are available in Inspector:
  - Use Windows Dark: reads AppsUseLightTheme registry value and applies mapped palette.
  - Toggle Titlebar Dark: toggles DWM immersive dark titlebar on target top-level window.

Current limitations
- This is a preview layer only; values are not persisted yet.
- Themed push buttons and some combo parts may ignore WM_CTLCOLOR-based colors.
- Some REAPER controls are owner/custom-drawn and may need per-control subclass hooks.

Next likely steps
- Add profile persistence (save/load/delete) using WDL helpers.
- Add optional per-control-ID overrides for stubborn custom-drawn controls.
- Add import/export for style profiles.
