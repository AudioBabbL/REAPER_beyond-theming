#include <windows.h>
#include <commctrl.h>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cctype>
#include <unordered_map>

#include "../REAPER_SDK/reaper_plugin.h"

#ifndef WDL_INT64
#define WDL_INT64 INT64
#endif

#define REAPERAPI_IMPLEMENT
#include "../REAPER_SDK/reaper_plugin_functions.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")

#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

extern "C" HRESULT WINAPI DwmGetWindowAttribute(HWND hwnd, DWORD dwAttribute, PVOID pvAttribute, DWORD cbAttribute);
extern "C" HRESULT WINAPI DwmSetWindowAttribute(HWND hwnd, DWORD dwAttribute, LPCVOID pvAttribute, DWORD cbAttribute);

namespace {
constexpr char kActionId[] = "BEYONDTHEMING_UI_HELPER";
constexpr char kActionDesc[] = "UI Helper";
constexpr char kMenuFolder[] = "Beyond Theming";
constexpr char kWindowClassName[] = "BeyondThemingUIHelperWindow";
constexpr char kOverlayClassName[] = "BeyondThemingHighlightOverlay";
constexpr char kInspectorClassName[] = "BeyondThemingStyleInspector";

constexpr int IDC_LIST = 1001;
constexpr int IDC_REFRESH = 1002;
constexpr int IDC_IDENTIFY = 1003;
constexpr int IDC_CLOSE = 1004;
constexpr int IDC_INSPECTOR_TEXT = 2001;
constexpr int IDC_PREVIEW_WIN_BG_LABEL = 2100;
constexpr int IDC_PREVIEW_WIN_BG_EDIT = 2101;
constexpr int IDC_PREVIEW_WIN_TEXT_LABEL = 2102;
constexpr int IDC_PREVIEW_WIN_TEXT_EDIT = 2103;
constexpr int IDC_PREVIEW_BTN_BG_LABEL = 2104;
constexpr int IDC_PREVIEW_BTN_BG_EDIT = 2105;
constexpr int IDC_PREVIEW_BTN_TEXT_LABEL = 2106;
constexpr int IDC_PREVIEW_BTN_TEXT_EDIT = 2107;
constexpr int IDC_PREVIEW_EDIT_BG_LABEL = 2108;
constexpr int IDC_PREVIEW_EDIT_BG_EDIT = 2109;
constexpr int IDC_PREVIEW_EDIT_TEXT_LABEL = 2110;
constexpr int IDC_PREVIEW_EDIT_TEXT_EDIT = 2111;
constexpr int IDC_PREVIEW_LIST_BG_LABEL = 2112;
constexpr int IDC_PREVIEW_LIST_BG_EDIT = 2113;
constexpr int IDC_PREVIEW_LIST_TEXT_LABEL = 2114;
constexpr int IDC_PREVIEW_LIST_TEXT_EDIT = 2115;
constexpr int IDC_PREVIEW_APPLY = 2116;
constexpr int IDC_PREVIEW_CLEAR = 2117;
constexpr int IDC_PREVIEW_STATIC_TEXT_LABEL = 2118;
constexpr int IDC_PREVIEW_STATIC_TEXT_EDIT = 2119;
constexpr int IDC_PREVIEW_CHECK_TEXT_LABEL = 2120;
constexpr int IDC_PREVIEW_CHECK_TEXT_EDIT = 2121;
constexpr int IDC_PREVIEW_GROUP_TEXT_LABEL = 2122;
constexpr int IDC_PREVIEW_GROUP_TEXT_EDIT = 2123;
constexpr int IDC_PREVIEW_USE_WINDOWS_DARK = 2124;
constexpr int IDC_PREVIEW_TOGGLE_TITLEBAR_DARK = 2125;
constexpr UINT_PTR IDT_HIGHLIGHT_TRACK = 1;
constexpr int kBorderThickness = 5;
constexpr COLORREF kOverlayKeyColor = RGB(1, 2, 3);
constexpr COLORREF kHighlightColor = RGB(255, 0, 255);

REAPER_PLUGIN_HINSTANCE g_hInstance = nullptr;
reaper_plugin_info_t* g_rec = nullptr;
HWND g_hwndHelper = nullptr;
HWND g_hwndOverlay = nullptr;
HWND g_hwndInspector = nullptr;
HWND g_hwndInspectorText = nullptr;
HWND g_hwndPreviewWinBgLabel = nullptr;
HWND g_hwndPreviewWinBgEdit = nullptr;
HWND g_hwndPreviewWinTextLabel = nullptr;
HWND g_hwndPreviewWinTextEdit = nullptr;
HWND g_hwndPreviewBtnBgLabel = nullptr;
HWND g_hwndPreviewBtnBgEdit = nullptr;
HWND g_hwndPreviewBtnTextLabel = nullptr;
HWND g_hwndPreviewBtnTextEdit = nullptr;
HWND g_hwndPreviewEditBgLabel = nullptr;
HWND g_hwndPreviewEditBgEdit = nullptr;
HWND g_hwndPreviewEditTextLabel = nullptr;
HWND g_hwndPreviewEditTextEdit = nullptr;
HWND g_hwndPreviewListBgLabel = nullptr;
HWND g_hwndPreviewListBgEdit = nullptr;
HWND g_hwndPreviewListTextLabel = nullptr;
HWND g_hwndPreviewListTextEdit = nullptr;
HWND g_hwndPreviewStaticTextLabel = nullptr;
HWND g_hwndPreviewStaticTextEdit = nullptr;
HWND g_hwndPreviewCheckTextLabel = nullptr;
HWND g_hwndPreviewCheckTextEdit = nullptr;
HWND g_hwndPreviewGroupTextLabel = nullptr;
HWND g_hwndPreviewGroupTextEdit = nullptr;
HWND g_hwndPreviewApplyButton = nullptr;
HWND g_hwndPreviewClearButton = nullptr;
HWND g_hwndPreviewUseWindowsDarkButton = nullptr;
HWND g_hwndPreviewToggleTitlebarDarkButton = nullptr;
HWND g_highlightTarget = nullptr;
HWND g_inspectorTarget = nullptr;
int g_commandId = 0;
bool g_menuInstalled = false;

struct WindowEntry {
  HWND hwnd = nullptr;
  std::string title;
  std::string className;
};

std::vector<WindowEntry> g_entries;

gaccel_register_t g_actionReg{};

bool GetTargetFrameRect(HWND hwnd, RECT* outRect);
void ApplyPreviewFromInspectorInputs(HWND inspectorHwnd);
void RemovePreview(HWND hwnd);
bool ApplyPreview(
  HWND hwnd,
  COLORREF windowBgColor,
  COLORREF windowTextColor,
  COLORREF buttonBgColor,
  COLORREF buttonTextColor,
  COLORREF editBgColor,
  COLORREF editTextColor,
  COLORREF listBgColor,
  COLORREF listTextColor,
  COLORREF staticTextColor,
  COLORREF checkboxTextColor,
  COLORREF groupBoxTextColor
);

bool SetImmersiveDarkMode(HWND hwnd, BOOL enabled);
bool QueryImmersiveDarkMode(HWND hwnd, BOOL* outEnabled);
HWND GetTargetTopLevelWindow(HWND hwnd);

struct PreviewState {
  HWND hwnd = nullptr;
  WNDPROC oldProc = nullptr;
  COLORREF windowBgColor = RGB(40, 40, 40);
  COLORREF windowTextColor = RGB(255, 255, 255);
  COLORREF buttonBgColor = RGB(80, 80, 80);
  COLORREF buttonTextColor = RGB(255, 255, 255);
  COLORREF editBgColor = RGB(30, 30, 30);
  COLORREF editTextColor = RGB(255, 255, 255);
  COLORREF listBgColor = RGB(20, 20, 20);
  COLORREF listTextColor = RGB(255, 255, 255);
  COLORREF staticTextColor = RGB(255, 255, 255);
  COLORREF checkboxTextColor = RGB(255, 255, 255);
  COLORREF groupBoxTextColor = RGB(255, 255, 255);
  HBRUSH windowBgBrush = nullptr;
  HBRUSH buttonBgBrush = nullptr;
  HBRUSH editBgBrush = nullptr;
  HBRUSH listBgBrush = nullptr;
};

std::unordered_map<HWND, PreviewState> g_previewStates;

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

std::string HwndToHex(HWND hwnd) {
  std::ostringstream output;
  output << "0x" << std::uppercase << std::hex << std::setw(sizeof(void*) * 2) << std::setfill('0') << reinterpret_cast<UINT_PTR>(hwnd);
  return output.str();
}

std::string ColorRefToHex(COLORREF color) {
  std::ostringstream output;
  output << "#"
         << std::uppercase << std::hex << std::setfill('0')
         << std::setw(2) << static_cast<int>(GetRValue(color))
         << std::setw(2) << static_cast<int>(GetGValue(color))
         << std::setw(2) << static_cast<int>(GetBValue(color));
  return output.str();
}

std::string TrimCopy(const std::string& value) {
  size_t start = 0;
  while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) {
    ++start;
  }

  size_t end = value.size();
  while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
    --end;
  }

  return value.substr(start, end - start);
}

bool ParseHexColor(const std::string& input, COLORREF* outColor) {
  if (!outColor) return false;

  std::string text = TrimCopy(input);
  if (!text.empty() && text[0] == '#') {
    text.erase(0, 1);
  }

  if (text.size() != 6) return false;

  unsigned int value = 0;
  std::istringstream parser(text);
  parser >> std::hex >> value;
  if (parser.fail()) return false;

  BYTE red = static_cast<BYTE>((value >> 16) & 0xFF);
  BYTE green = static_cast<BYTE>((value >> 8) & 0xFF);
  BYTE blue = static_cast<BYTE>(value & 0xFF);
  *outColor = RGB(red, green, blue);
  return true;
}

BOOL CALLBACK InvalidateChildProc(HWND child, LPARAM) {
  InvalidateRect(child, nullptr, TRUE);
  return TRUE;
}

bool IsCheckboxLikeButtonType(DWORD_PTR type) {
  return type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_RADIOBUTTON ||
         type == BS_AUTORADIOBUTTON || type == BS_3STATE || type == BS_AUTO3STATE;
}

bool IsWindowClassA(HWND hwnd, const char* expectedClass) {
  char className[64] = {};
  GetClassNameA(hwnd, className, sizeof(className));
  return _stricmp(className, expectedClass) == 0;
}

struct PreviewColorPack {
  COLORREF windowBgColor = RGB(40, 40, 40);
  COLORREF windowTextColor = RGB(255, 255, 255);
  COLORREF buttonBgColor = RGB(80, 80, 80);
  COLORREF buttonTextColor = RGB(255, 255, 255);
  COLORREF editBgColor = RGB(30, 30, 30);
  COLORREF editTextColor = RGB(255, 255, 255);
  COLORREF listBgColor = RGB(20, 20, 20);
  COLORREF listTextColor = RGB(255, 255, 255);
  COLORREF staticTextColor = RGB(255, 255, 255);
  COLORREF checkboxTextColor = RGB(255, 255, 255);
  COLORREF groupBoxTextColor = RGB(255, 255, 255);
};

struct ApplyNestedDialogsCtx {
  const PreviewColorPack* colors = nullptr;
};

struct CommonControlColorCtx {
  COLORREF listBgColor = RGB(20, 20, 20);
  COLORREF listTextColor = RGB(255, 255, 255);
  bool useDefaults = false;
};

BOOL CALLBACK EnumApplyNestedDialogsProc(HWND child, LPARAM lParam) {
  auto* ctx = reinterpret_cast<ApplyNestedDialogsCtx*>(lParam);
  if (!ctx || !ctx->colors) return TRUE;

  if (!IsWindowClassA(child, "#32770")) return TRUE;

  const PreviewColorPack& c = *ctx->colors;
  ApplyPreview(child,
    c.windowBgColor,
    c.windowTextColor,
    c.buttonBgColor,
    c.buttonTextColor,
    c.editBgColor,
    c.editTextColor,
    c.listBgColor,
    c.listTextColor,
    c.staticTextColor,
    c.checkboxTextColor,
    c.groupBoxTextColor);
  return TRUE;
}

BOOL CALLBACK EnumClearNestedDialogsProc(HWND child, LPARAM) {
  if (IsWindowClassA(child, "#32770")) {
    RemovePreview(child);
  }
  return TRUE;
}

BOOL CALLBACK EnumApplyCommonControlColorsProc(HWND child, LPARAM lParam) {
  auto* ctx = reinterpret_cast<CommonControlColorCtx*>(lParam);
  if (!ctx) return TRUE;

  if (IsWindowClassA(child, "SysTreeView32")) {
    COLORREF bg = ctx->useDefaults ? CLR_DEFAULT : ctx->listBgColor;
    COLORREF text = ctx->useDefaults ? CLR_DEFAULT : ctx->listTextColor;
    SendMessage(child, TVM_SETBKCOLOR, 0, static_cast<LPARAM>(bg));
    SendMessage(child, TVM_SETTEXTCOLOR, 0, static_cast<LPARAM>(text));
    SendMessage(child, TVM_SETLINECOLOR, 0, static_cast<LPARAM>(text));
    InvalidateRect(child, nullptr, TRUE);
    UpdateWindow(child);
  } else if (IsWindowClassA(child, "SysListView32")) {
    COLORREF bg = ctx->useDefaults ? CLR_DEFAULT : ctx->listBgColor;
    COLORREF text = ctx->useDefaults ? CLR_DEFAULT : ctx->listTextColor;
    SendMessage(child, LVM_SETBKCOLOR, 0, static_cast<LPARAM>(bg));
    SendMessage(child, LVM_SETTEXTBKCOLOR, 0, static_cast<LPARAM>(bg));
    SendMessage(child, LVM_SETTEXTCOLOR, 0, static_cast<LPARAM>(text));
    InvalidateRect(child, nullptr, TRUE);
    UpdateWindow(child);
  }

  return TRUE;
}

void ApplyPreviewToPaneTargets(HWND target, const PreviewColorPack& colors) {
  if (!IsWindow(target)) return;

  ApplyNestedDialogsCtx nestedCtx;
  nestedCtx.colors = &colors;
  EnumChildWindows(target, EnumApplyNestedDialogsProc, reinterpret_cast<LPARAM>(&nestedCtx));

  CommonControlColorCtx commonCtx;
  commonCtx.listBgColor = colors.listBgColor;
  commonCtx.listTextColor = colors.listTextColor;
  commonCtx.useDefaults = false;
  EnumChildWindows(target, EnumApplyCommonControlColorsProc, reinterpret_cast<LPARAM>(&commonCtx));
}

void ClearPreviewFromPaneTargets(HWND target) {
  if (!IsWindow(target)) return;

  EnumChildWindows(target, EnumClearNestedDialogsProc, 0);

  CommonControlColorCtx commonCtx;
  commonCtx.useDefaults = true;
  EnumChildWindows(target, EnumApplyCommonControlColorsProc, reinterpret_cast<LPARAM>(&commonCtx));
}

bool ReadWindowsAppsUseLightTheme(DWORD* outValue) {
  if (!outValue) return false;

HKEY key = nullptr;
  LONG openResult = RegOpenKeyExA(
    HKEY_CURRENT_USER,
    "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
    0,
    KEY_QUERY_VALUE,
    &key
  );
  if (openResult != ERROR_SUCCESS || !key) return false;

  DWORD value = 1;
  DWORD type = 0;
  DWORD size = sizeof(value);
  LONG queryResult = RegQueryValueExA(key, "AppsUseLightTheme", nullptr, &type, reinterpret_cast<LPBYTE>(&value), &size);
  RegCloseKey(key);

  if (queryResult != ERROR_SUCCESS || type != REG_DWORD || size != sizeof(value)) return false;
  *outValue = value;
  return true;
}

void SetPreviewEditorsToWindowsThemePalette(bool darkMode) {
  if (!g_hwndPreviewWinBgEdit || !g_hwndPreviewWinTextEdit || !g_hwndPreviewBtnBgEdit || !g_hwndPreviewBtnTextEdit ||
      !g_hwndPreviewEditBgEdit || !g_hwndPreviewEditTextEdit || !g_hwndPreviewListBgEdit || !g_hwndPreviewListTextEdit ||
      !g_hwndPreviewStaticTextEdit || !g_hwndPreviewCheckTextEdit || !g_hwndPreviewGroupTextEdit) {
    return;
  }

  if (darkMode) {
    SetWindowTextA(g_hwndPreviewWinBgEdit, "#202020");
    SetWindowTextA(g_hwndPreviewWinTextEdit, "#E0E0E0");
    SetWindowTextA(g_hwndPreviewBtnBgEdit, "#2E2E2E");
    SetWindowTextA(g_hwndPreviewBtnTextEdit, "#F0F0F0");
    SetWindowTextA(g_hwndPreviewEditBgEdit, "#1A1A1A");
    SetWindowTextA(g_hwndPreviewEditTextEdit, "#F0F0F0");
    SetWindowTextA(g_hwndPreviewListBgEdit, "#1A1A1A");
    SetWindowTextA(g_hwndPreviewListTextEdit, "#F0F0F0");
    SetWindowTextA(g_hwndPreviewStaticTextEdit, "#DADADA");
    SetWindowTextA(g_hwndPreviewCheckTextEdit, "#DADADA");
    SetWindowTextA(g_hwndPreviewGroupTextEdit, "#DADADA");
  } else {
    SetWindowTextA(g_hwndPreviewWinBgEdit, "#F0F0F0");
    SetWindowTextA(g_hwndPreviewWinTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewBtnBgEdit, "#F0F0F0");
    SetWindowTextA(g_hwndPreviewBtnTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewEditBgEdit, "#FFFFFF");
    SetWindowTextA(g_hwndPreviewEditTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewListBgEdit, "#FFFFFF");
    SetWindowTextA(g_hwndPreviewListTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewStaticTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewCheckTextEdit, "#000000");
    SetWindowTextA(g_hwndPreviewGroupTextEdit, "#000000");
  }
}

void ApplyWindowsDarkPresetFromInspector(HWND inspectorHwnd) {
  DWORD appsUseLightTheme = 1;
  if (!ReadWindowsAppsUseLightTheme(&appsUseLightTheme)) {
    MessageBoxA(inspectorHwnd,
      "Could not read Windows theme preference from AppsUseLightTheme.",
      "UI Helper",
      MB_ICONWARNING | MB_OK);
    return;
  }

  const bool darkMode = appsUseLightTheme == 0;
  SetPreviewEditorsToWindowsThemePalette(darkMode);
  ApplyPreviewFromInspectorInputs(inspectorHwnd);
}

HWND GetTargetTopLevelWindow(HWND hwnd) {
  if (!IsWindow(hwnd)) return nullptr;
  HWND root = GetAncestor(hwnd, GA_ROOT);
  return root ? root : hwnd;
}

bool SetImmersiveDarkMode(HWND hwnd, BOOL enabled) {
  if (!IsWindow(hwnd)) return false;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
  const DWORD attrPrimary = DWMWA_USE_IMMERSIVE_DARK_MODE;
  const DWORD attrFallback = 19;

  HRESULT hr = DwmSetWindowAttribute(hwnd, attrPrimary, &enabled, sizeof(enabled));
  if (SUCCEEDED(hr)) return true;

  hr = DwmSetWindowAttribute(hwnd, attrFallback, &enabled, sizeof(enabled));
  return SUCCEEDED(hr);
}

bool QueryImmersiveDarkMode(HWND hwnd, BOOL* outEnabled) {
  if (!IsWindow(hwnd) || !outEnabled) return false;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
  const DWORD attrPrimary = DWMWA_USE_IMMERSIVE_DARK_MODE;
  const DWORD attrFallback = 19;

  BOOL enabled = FALSE;
  HRESULT hr = DwmGetWindowAttribute(hwnd, attrPrimary, &enabled, sizeof(enabled));
  if (SUCCEEDED(hr)) {
    *outEnabled = enabled;
    return true;
  }

  hr = DwmGetWindowAttribute(hwnd, attrFallback, &enabled, sizeof(enabled));
  if (SUCCEEDED(hr)) {
    *outEnabled = enabled;
    return true;
  }

  return false;
}

void ToggleTitleBarDarkModeFromInspector(HWND inspectorHwnd) {
  if (!IsWindow(g_inspectorTarget)) {
    MessageBoxA(inspectorHwnd, "Selected target window is no longer valid.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

  HWND topLevel = GetTargetTopLevelWindow(g_inspectorTarget);
  if (!topLevel || !IsWindow(topLevel)) {
    MessageBoxA(inspectorHwnd, "Could not resolve top-level window for target.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

  BOOL current = FALSE;
  BOOL desired = TRUE;
  if (QueryImmersiveDarkMode(topLevel, &current)) {
    desired = current ? FALSE : TRUE;
  }

  if (!SetImmersiveDarkMode(topLevel, desired)) {
    MessageBoxA(inspectorHwnd,
      "DWM immersive dark title bar is not available for this window/OS build.",
      "UI Helper",
      MB_ICONWARNING | MB_OK);
    return;
  }

  SetWindowPos(topLevel, nullptr, 0, 0, 0, 0,
    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

  MessageBoxA(inspectorHwnd,
    desired ? "Enabled immersive dark title bar." : "Disabled immersive dark title bar.",
    "UI Helper",
    MB_OK);
}

LRESULT CALLBACK PreviewWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  auto stateIt = g_previewStates.find(hwnd);
  if (stateIt == g_previewStates.end()) {
    return DefWindowProc(hwnd, msg, wParam, lParam);
  }

  PreviewState& state = stateIt->second;

  switch (msg) {
    case WM_ERASEBKGND: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      RECT rc{};
      GetClientRect(hwnd, &rc);
      FillRect(dc, &rc, state.windowBgBrush);
      return 1;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORBTN: {
      HDC dc = reinterpret_cast<HDC>(wParam);
      HWND child = reinterpret_cast<HWND>(lParam);

      if (msg == WM_CTLCOLORSTATIC && child && IsWindowClassA(child, "Button")) {
        LONG_PTR childStyle = GetWindowLongPtr(child, GWL_STYLE);
        DWORD_PTR type = static_cast<DWORD_PTR>(childStyle) & BS_TYPEMASK;
        if (type == BS_GROUPBOX) {
          SetTextColor(dc, state.groupBoxTextColor);
          SetBkColor(dc, state.windowBgColor);
          return reinterpret_cast<INT_PTR>(state.windowBgBrush);
        }
      }

      if (msg == WM_CTLCOLORBTN) {
        if (child && IsWindowClassA(child, "Button")) {
          LONG_PTR childStyle = GetWindowLongPtr(child, GWL_STYLE);
          DWORD_PTR type = static_cast<DWORD_PTR>(childStyle) & BS_TYPEMASK;
          if (type == BS_GROUPBOX) {
            SetTextColor(dc, state.groupBoxTextColor);
            SetBkColor(dc, state.windowBgColor);
            return reinterpret_cast<INT_PTR>(state.windowBgBrush);
          }
          if (IsCheckboxLikeButtonType(type)) {
            SetTextColor(dc, state.checkboxTextColor);
            SetBkColor(dc, state.windowBgColor);
            return reinterpret_cast<INT_PTR>(state.windowBgBrush);
          }
        }

        SetTextColor(dc, state.buttonTextColor);
        SetBkColor(dc, state.buttonBgColor);
        return reinterpret_cast<INT_PTR>(state.buttonBgBrush);
      }

      if (msg == WM_CTLCOLOREDIT) {
        SetTextColor(dc, state.editTextColor);
        SetBkColor(dc, state.editBgColor);
        return reinterpret_cast<INT_PTR>(state.editBgBrush);
      }

      if (msg == WM_CTLCOLORLISTBOX) {
        SetTextColor(dc, state.listTextColor);
        SetBkColor(dc, state.listBgColor);
        return reinterpret_cast<INT_PTR>(state.listBgBrush);
      }

      if (msg == WM_CTLCOLORSTATIC) {
        SetTextColor(dc, state.staticTextColor);
        SetBkColor(dc, state.windowBgColor);
        return reinterpret_cast<INT_PTR>(state.windowBgBrush);
      }

      SetTextColor(dc, state.windowTextColor);
      SetBkColor(dc, state.windowBgColor);
      return reinterpret_cast<INT_PTR>(state.windowBgBrush);
    }
  }

  return CallWindowProc(state.oldProc, hwnd, msg, wParam, lParam);
}

void RemovePreview(HWND hwnd) {
  auto it = g_previewStates.find(hwnd);
  if (it == g_previewStates.end()) return;

  PreviewState state = it->second;
  g_previewStates.erase(it);

  if (IsWindow(hwnd) && state.oldProc) {
    SetWindowLongPtr(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(state.oldProc));
  }

  if (state.windowBgBrush) DeleteObject(state.windowBgBrush);
  if (state.buttonBgBrush) DeleteObject(state.buttonBgBrush);
  if (state.editBgBrush) DeleteObject(state.editBgBrush);
  if (state.listBgBrush) DeleteObject(state.listBgBrush);

  if (IsWindow(hwnd)) {
    InvalidateRect(hwnd, nullptr, TRUE);
    EnumChildWindows(hwnd, InvalidateChildProc, 0);
    UpdateWindow(hwnd);
  }
}

void RemoveAllPreviews() {
  std::vector<HWND> targets;
  targets.reserve(g_previewStates.size());
  for (const auto& entry : g_previewStates) {
    targets.push_back(entry.first);
  }

  for (HWND hwnd : targets) {
    RemovePreview(hwnd);
  }
}

bool ApplyPreview(
  HWND hwnd,
  COLORREF windowBgColor,
  COLORREF windowTextColor,
  COLORREF buttonBgColor,
  COLORREF buttonTextColor,
  COLORREF editBgColor,
  COLORREF editTextColor,
  COLORREF listBgColor,
  COLORREF listTextColor,
  COLORREF staticTextColor,
  COLORREF checkboxTextColor,
  COLORREF groupBoxTextColor
) {
  if (!IsWindow(hwnd)) return false;

  RemovePreview(hwnd);

  HBRUSH windowBgBrush = CreateSolidBrush(windowBgColor);
  HBRUSH buttonBgBrush = CreateSolidBrush(buttonBgColor);
  HBRUSH editBgBrush = CreateSolidBrush(editBgColor);
  HBRUSH listBgBrush = CreateSolidBrush(listBgColor);
  if (!windowBgBrush || !buttonBgBrush || !editBgBrush || !listBgBrush) {
    if (windowBgBrush) DeleteObject(windowBgBrush);
    if (buttonBgBrush) DeleteObject(buttonBgBrush);
    if (editBgBrush) DeleteObject(editBgBrush);
    if (listBgBrush) DeleteObject(listBgBrush);
    return false;
  }

  WNDPROC oldProc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(PreviewWindowProc)));
  if (!oldProc) {
    DeleteObject(windowBgBrush);
    DeleteObject(buttonBgBrush);
    DeleteObject(editBgBrush);
    DeleteObject(listBgBrush);
    return false;
  }

  PreviewState state;
  state.hwnd = hwnd;
  state.oldProc = oldProc;
  state.windowBgColor = windowBgColor;
  state.windowTextColor = windowTextColor;
  state.buttonBgColor = buttonBgColor;
  state.buttonTextColor = buttonTextColor;
  state.editBgColor = editBgColor;
  state.editTextColor = editTextColor;
  state.listBgColor = listBgColor;
  state.listTextColor = listTextColor;
  state.staticTextColor = staticTextColor;
  state.checkboxTextColor = checkboxTextColor;
  state.groupBoxTextColor = groupBoxTextColor;
  state.windowBgBrush = windowBgBrush;
  state.buttonBgBrush = buttonBgBrush;
  state.editBgBrush = editBgBrush;
  state.listBgBrush = listBgBrush;
  g_previewStates[hwnd] = state;

  InvalidateRect(hwnd, nullptr, TRUE);
  EnumChildWindows(hwnd, InvalidateChildProc, 0);
  UpdateWindow(hwnd);
  return true;
}

std::string DwordToHex(DWORD_PTR value) {
  std::ostringstream output;
  output << "0x" << std::uppercase << std::hex << value;
  return output.str();
}

std::string DescribeClassBackgroundBrush(HWND hwnd) {
  ULONG_PTR rawBrush = GetClassLongPtr(hwnd, GCLP_HBRBACKGROUND);
  if (!rawBrush) return "none";

  if (rawBrush <= static_cast<ULONG_PTR>(COLOR_MENUBAR + 1)) {
    int sysColorIndex = static_cast<int>(rawBrush) - 1;
    if (sysColorIndex >= 0) {
      return "SystemColor[" + std::to_string(sysColorIndex) + "] " + ColorRefToHex(GetSysColor(sysColorIndex));
    }
  }

  LOGBRUSH brushInfo{};
  if (GetObject(reinterpret_cast<HBRUSH>(rawBrush), sizeof(brushInfo), &brushInfo) == sizeof(brushInfo)) {
    if (brushInfo.lbStyle == BS_SOLID) {
      return "SolidBrush " + ColorRefToHex(brushInfo.lbColor);
    }
    return "Brush style=" + std::to_string(brushInfo.lbStyle);
  }

  return "Custom brush handle=" + DwordToHex(rawBrush);
}

std::string DescribeDwmColor(HWND hwnd, DWORD attribute) {
  COLORREF color = 0;
  HRESULT hr = DwmGetWindowAttribute(hwnd, attribute, &color, sizeof(color));
  if (FAILED(hr)) return "n/a";
  return ColorRefToHex(color);
}

std::string DescribeFont(HWND hwnd) {
  HFONT font = reinterpret_cast<HFONT>(SendMessage(hwnd, WM_GETFONT, 0, 0));
  if (!font) return "none";

  LOGFONTA lf{};
  if (GetObjectA(font, sizeof(lf), &lf) != sizeof(lf)) {
    return "HFONT=" + DwordToHex(reinterpret_cast<DWORD_PTR>(font));
  }

  std::ostringstream output;
  output << lf.lfFaceName
         << " (h=" << lf.lfHeight
         << ", w=" << lf.lfWidth
         << ", weight=" << lf.lfWeight
         << ", italic=" << (lf.lfItalic ? "yes" : "no")
         << ")";
  return output.str();
}

struct ButtonEnumCtx {
  std::ostringstream* output = nullptr;
  int count = 0;
};

struct ChildEnumCtx {
  std::ostringstream* output = nullptr;
  int count = 0;
};

struct TargetGroupEnumCtx {
  std::vector<std::string> staticTextTargets;
  std::vector<std::string> editTargets;
  std::vector<std::string> listTargets;
  std::vector<std::string> comboTargets;
  std::vector<std::string> checkboxRadioTargets;
  std::vector<std::string> groupBoxTargets;
  std::vector<std::string> pushButtonTargets;
};

std::string JoinHints(const std::vector<std::string>& hints) {
  if (hints.empty()) return "none";

  std::ostringstream output;
  for (size_t i = 0; i < hints.size(); ++i) {
    if (i > 0) output << ", ";
    output << hints[i];
  }
  return output.str();
}

std::string DescribeControlRole(const std::string& className, DWORD_PTR style) {
  const std::string lowerClass = ToLower(className);
  if (lowerClass == "button") {
    DWORD_PTR type = style & BS_TYPEMASK;
    switch (type) {
      case BS_PUSHBUTTON: return "push button";
      case BS_DEFPUSHBUTTON: return "default push button";
      case BS_CHECKBOX: return "checkbox";
      case BS_AUTOCHECKBOX: return "auto checkbox";
      case BS_RADIOBUTTON: return "radio button";
      case BS_3STATE: return "3-state checkbox";
      case BS_AUTO3STATE: return "auto 3-state checkbox";
      case BS_GROUPBOX: return "group box";
      case BS_AUTORADIOBUTTON: return "auto radio button";
      case BS_OWNERDRAW: return "owner-draw button";
#ifdef BS_COMMANDLINK
      case BS_COMMANDLINK: return "command link";
#endif
#ifdef BS_DEFCOMMANDLINK
      case BS_DEFCOMMANDLINK: return "default command link";
#endif
#ifdef BS_SPLITBUTTON
      case BS_SPLITBUTTON: return "split button";
#endif
#ifdef BS_DEFSPLITBUTTON
      case BS_DEFSPLITBUTTON: return "default split button";
#endif
      default: return "button";
    }
  }

  if (lowerClass == "static") {
    if ((style & SS_TYPEMASK) == SS_OWNERDRAW) return "owner-draw static";
    return "static";
  }

  if (lowerClass == "edit") return "edit";
  if (lowerClass == "listbox") return "listbox";
  if (lowerClass == "combobox") return "combobox";
  if (lowerClass == "syslistview32") return "list view";
  if (lowerClass == "systreeview32") return "tree view";
  if (lowerClass == "rebarwindow32") return "rebar";

  return className;
}

std::string DescribePaintHints(HWND hwnd, const std::string& className, DWORD_PTR style, DWORD_PTR exStyle) {
  std::vector<std::string> hints;
  const std::string lowerClass = ToLower(className);

  DWORD_PTR wndProc = static_cast<DWORD_PTR>(GetWindowLongPtr(hwnd, GWLP_WNDPROC));
  DWORD_PTR clsProc = static_cast<DWORD_PTR>(GetClassLongPtr(hwnd, GCLP_WNDPROC));
  if (wndProc && clsProc && wndProc != clsProc) {
    hints.push_back("subclassed");
  }

  if (lowerClass == "button" && ((style & BS_TYPEMASK) == BS_OWNERDRAW || (style & BS_FLAT))) {
    hints.push_back("button custom-draw/owner-draw possible");
  }
  if (lowerClass == "static" && ((style & SS_TYPEMASK) == SS_OWNERDRAW)) {
    hints.push_back("owner-draw static");
  }
  if (lowerClass == "listbox" && (style & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE))) {
    hints.push_back("owner-draw listbox");
  }
  if (lowerClass == "combobox" && (style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE))) {
    hints.push_back("owner-draw combobox");
  }
  if (exStyle & WS_EX_LAYERED) {
    hints.push_back("layered");
  }
  if (exStyle & WS_EX_COMPOSITED) {
    hints.push_back("composited");
  }

  using GetWindowThemeFn = HANDLE (WINAPI*)(HWND);
  static GetWindowThemeFn getWindowTheme = []() -> GetWindowThemeFn {
    HMODULE module = GetModuleHandleA("uxtheme.dll");
    if (!module) {
      module = LoadLibraryA("uxtheme.dll");
    }
    if (!module) return nullptr;
    return reinterpret_cast<GetWindowThemeFn>(GetProcAddress(module, "GetWindowTheme"));
  }();

  HANDLE theme = getWindowTheme ? getWindowTheme(hwnd) : nullptr;
  if (theme) {
    hints.push_back("uxtheme-enabled");
  }

  return JoinHints(hints);
}

std::string BuildControlRef(HWND hwnd, int ctrlId, const std::string& className, const std::string& text) {
  std::ostringstream output;
  output << "ID=" << ctrlId
         << " " << className
         << " HWND=" << HwndToHex(hwnd);
  if (!text.empty()) {
    output << " Text=\"" << text << "\"";
  }
  return output.str();
}

void AddTargetExample(std::vector<std::string>& targets, const std::string& value) {
  constexpr size_t kMaxExamples = 8;
  if (targets.size() < kMaxExamples) {
    targets.push_back(value);
  }
}

std::string DescribeColorRoute(const std::string& className, DWORD_PTR style) {
  const std::string lowerClass = ToLower(className);
  if (lowerClass == "static") {
    return "WM_CTLCOLORSTATIC (window text/bg channel)";
  }
  if (lowerClass == "edit") {
    return "WM_CTLCOLOREDIT (edit text/bg channel)";
  }
  if (lowerClass == "listbox") {
    return "WM_CTLCOLORLISTBOX (list text/bg channel)";
  }
  if (lowerClass == "combobox") {
    return "ComboBox uses child EDIT/LISTBOX paint paths; parent WM_CTLCOLOR is partial";
  }
  if (lowerClass == "button") {
    DWORD_PTR type = style & BS_TYPEMASK;
    if (type == BS_GROUPBOX) {
      return "Group box text via WM_CTLCOLORSTATIC/WM_CTLCOLORBTN (theme dependent)";
    }
    if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_RADIOBUTTON ||
        type == BS_AUTORADIOBUTTON || type == BS_3STATE || type == BS_AUTO3STATE) {
      return "Checkbox/radio text via WM_CTLCOLORBTN (theme dependent)";
    }
    if (type == BS_OWNERDRAW) {
      return "Owner-draw button: colors from WM_DRAWITEM/custom draw";
    }
    return "Push button is usually theme-rendered; WM_CTLCOLORBTN often limited";
  }
  if (lowerClass == "systreeview32" || lowerClass == "syslistview32") {
    return "Common controls often require control-specific messages (e.g. TVM_/LVM_)";
  }
  return "Unknown/custom route; inspect subclass/owner-draw path";
}

std::string JoinExamples(const std::vector<std::string>& values) {
  if (values.empty()) return "none";

  std::ostringstream output;
  for (size_t i = 0; i < values.size(); ++i) {
    if (i > 0) output << " || ";
    output << values[i];
  }
  return output.str();
}

BOOL CALLBACK EnumButtonChildrenProc(HWND child, LPARAM lParam) {
  auto* ctx = reinterpret_cast<ButtonEnumCtx*>(lParam);
  if (!ctx || !ctx->output) return TRUE;

  char cls[256] = {};
  GetClassNameA(child, cls, sizeof(cls));
  if (_stricmp(cls, "Button") != 0) return TRUE;

  char text[512] = {};
  GetWindowTextA(child, text, sizeof(text));
  LONG_PTR style = GetWindowLongPtr(child, GWL_STYLE);
  LONG_PTR exStyle = GetWindowLongPtr(child, GWL_EXSTYLE);

  *ctx->output << "  - HWND=" << HwndToHex(child)
               << " | Text=\"" << (text[0] ? text : "") << "\""
               << " | Style=" << DwordToHex(static_cast<DWORD_PTR>(style))
               << " | ExStyle=" << DwordToHex(static_cast<DWORD_PTR>(exStyle))
               << "\r\n";
  ctx->count++;
  return TRUE;
}

BOOL CALLBACK EnumDetailedChildrenProc(HWND child, LPARAM lParam) {
  auto* ctx = reinterpret_cast<ChildEnumCtx*>(lParam);
  if (!ctx || !ctx->output) return TRUE;

  char cls[256] = {};
  char text[512] = {};
  GetClassNameA(child, cls, sizeof(cls));
  GetWindowTextA(child, text, sizeof(text));

  LONG_PTR style = GetWindowLongPtr(child, GWL_STYLE);
  LONG_PTR exStyle = GetWindowLongPtr(child, GWL_EXSTYLE);
  int ctrlId = GetDlgCtrlID(child);
  DWORD_PTR classStyle = static_cast<DWORD_PTR>(GetClassLongPtr(child, GCL_STYLE));
  UINT uiState = static_cast<UINT>(SendMessage(child, WM_QUERYUISTATE, 0, 0));

  *ctx->output << "  - HWND=" << HwndToHex(child)
               << " | ID=" << ctrlId
               << " | Class=" << cls
               << " | Role=" << DescribeControlRole(cls, static_cast<DWORD_PTR>(style))
               << " | Text=\"" << (text[0] ? text : "") << "\""
               << " | Style=" << DwordToHex(static_cast<DWORD_PTR>(style))
               << " | ExStyle=" << DwordToHex(static_cast<DWORD_PTR>(exStyle))
               << " | ClassStyle=" << DwordToHex(classStyle)
               << " | Font=" << DescribeFont(child)
               << " | PaintHints=" << DescribePaintHints(child, cls, static_cast<DWORD_PTR>(style), static_cast<DWORD_PTR>(exStyle))
               << " | ColorRoute=" << DescribeColorRoute(cls, static_cast<DWORD_PTR>(style))
               << " | UIState=" << DwordToHex(uiState)
               << "\r\n";
  ctx->count++;
  return TRUE;
}

BOOL CALLBACK EnumTargetGroupsProc(HWND child, LPARAM lParam) {
  auto* ctx = reinterpret_cast<TargetGroupEnumCtx*>(lParam);
  if (!ctx) return TRUE;

  char cls[256] = {};
  char text[512] = {};
  GetClassNameA(child, cls, sizeof(cls));
  GetWindowTextA(child, text, sizeof(text));
  LONG_PTR style = GetWindowLongPtr(child, GWL_STYLE);
  int ctrlId = GetDlgCtrlID(child);

  const std::string className = cls;
  const std::string textValue = text[0] ? text : "";
  const std::string controlRef = BuildControlRef(child, ctrlId, className, textValue);
  const std::string lowerClass = ToLower(className);

  if (lowerClass == "static") {
    AddTargetExample(ctx->staticTextTargets, controlRef);
  } else if (lowerClass == "edit") {
    AddTargetExample(ctx->editTargets, controlRef);
  } else if (lowerClass == "listbox") {
    AddTargetExample(ctx->listTargets, controlRef);
  } else if (lowerClass == "combobox") {
    AddTargetExample(ctx->comboTargets, controlRef);
  } else if (lowerClass == "button") {
    DWORD_PTR type = static_cast<DWORD_PTR>(style) & BS_TYPEMASK;
    if (type == BS_GROUPBOX) {
      AddTargetExample(ctx->groupBoxTargets, controlRef);
    } else if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_RADIOBUTTON ||
               type == BS_AUTORADIOBUTTON || type == BS_3STATE || type == BS_AUTO3STATE) {
      AddTargetExample(ctx->checkboxRadioTargets, controlRef);
    } else {
      AddTargetExample(ctx->pushButtonTargets, controlRef);
    }
  }

  return TRUE;
}

std::string BuildStyleReport(HWND hwnd) {
  if (!IsWindow(hwnd)) {
    return "Selected window is no longer valid.";
  }

  char title[1024] = {};
  char cls[256] = {};
  GetWindowTextA(hwnd, title, sizeof(title));
  GetClassNameA(hwnd, cls, sizeof(cls));

  DWORD pid = 0;
  DWORD tid = GetWindowThreadProcessId(hwnd, &pid);

  LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
  LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
  DWORD_PTR classStyle = static_cast<DWORD_PTR>(GetClassLongPtr(hwnd, GCL_STYLE));

  RECT winRect{};
  RECT clientRect{};
  RECT frameRect{};
  GetWindowRect(hwnd, &winRect);
  GetClientRect(hwnd, &clientRect);
  bool hasFrameRect = GetTargetFrameRect(hwnd, &frameRect);

  POINT pt{ clientRect.left, clientRect.top };
  ClientToScreen(hwnd, &pt);

  std::ostringstream report;
  report << "Window\r\n";
  report << "  Title: " << (title[0] ? title : "[Untitled Window]") << "\r\n";
  report << "  Class: " << cls << "\r\n";
  report << "  HWND: " << HwndToHex(hwnd) << "\r\n";
  report << "  PID/TID: " << pid << " / " << tid << "\r\n";
  report << "  Parent: " << HwndToHex(GetParent(hwnd)) << "\r\n";
  report << "  Owner: " << HwndToHex(GetWindow(hwnd, GW_OWNER)) << "\r\n";
  report << "  Visible/Enabled: " << (IsWindowVisible(hwnd) ? "yes" : "no")
         << " / " << (IsWindowEnabled(hwnd) ? "yes" : "no") << "\r\n";
  report << "\r\n";

  report << "Styles\r\n";
  report << "  Style: " << DwordToHex(static_cast<DWORD_PTR>(style)) << "\r\n";
  report << "  ExStyle: " << DwordToHex(static_cast<DWORD_PTR>(exStyle)) << "\r\n";
  report << "  ClassStyle: " << DwordToHex(classStyle) << "\r\n";
  report << "\r\n";

  report << "Geometry\r\n";
  report << "  WindowRect: L=" << winRect.left << " T=" << winRect.top << " R=" << winRect.right << " B=" << winRect.bottom << "\r\n";
  report << "  ClientRect: L=" << pt.x << " T=" << pt.y << " R=" << (pt.x + (clientRect.right - clientRect.left)) << " B=" << (pt.y + (clientRect.bottom - clientRect.top)) << "\r\n";
  if (hasFrameRect) {
    report << "  ExtendedFrameRect: L=" << frameRect.left << " T=" << frameRect.top << " R=" << frameRect.right << " B=" << frameRect.bottom << "\r\n";
  }
  report << "\r\n";

  report << "Colors / Theme (best effort)\r\n";
  report << "  Class background: " << DescribeClassBackgroundBrush(hwnd) << "\r\n";
  report << "  WM_GETFONT: " << DescribeFont(hwnd) << "\r\n";
  report << "  Sys COLOR_WINDOW: " << ColorRefToHex(GetSysColor(COLOR_WINDOW)) << "\r\n";
  report << "  Sys COLOR_WINDOWTEXT: " << ColorRefToHex(GetSysColor(COLOR_WINDOWTEXT)) << "\r\n";
  report << "  Sys COLOR_BTNFACE: " << ColorRefToHex(GetSysColor(COLOR_BTNFACE)) << "\r\n";
  report << "  Sys COLOR_BTNTEXT: " << ColorRefToHex(GetSysColor(COLOR_BTNTEXT)) << "\r\n";
  report << "  DWM Border/Caption/Text: "
         << DescribeDwmColor(hwnd, DWMWA_BORDER_COLOR) << " / "
         << DescribeDwmColor(hwnd, DWMWA_CAPTION_COLOR) << " / "
         << DescribeDwmColor(hwnd, DWMWA_TEXT_COLOR) << "\r\n";
  report << "\r\n";

  report << "Button Children\r\n";
  ButtonEnumCtx buttonCtx;
  buttonCtx.output = &report;
  EnumChildWindows(hwnd, EnumButtonChildrenProc, reinterpret_cast<LPARAM>(&buttonCtx));
  if (buttonCtx.count == 0) {
    report << "  (none detected)\r\n";
  }

  report << "\r\nChild Controls (detailed)\r\n";
  ChildEnumCtx childCtx;
  childCtx.output = &report;
  EnumChildWindows(hwnd, EnumDetailedChildrenProc, reinterpret_cast<LPARAM>(&childCtx));
  if (childCtx.count == 0) {
    report << "  (none detected)\r\n";
  }

  TargetGroupEnumCtx targetCtx;
  EnumChildWindows(hwnd, EnumTargetGroupsProc, reinterpret_cast<LPARAM>(&targetCtx));

  report << "\r\nTargetable Color Groups\r\n";
  report << "  Overall window background: "
         << "Dialog class " << cls
         << " via WM_ERASEBKGND / WM_CTLCOLORDLG (scope is dialog client area).\r\n";
  report << "  Overall window text (practical): mostly STATIC/group-box/checkbox label text, not full dialog chrome.\r\n";
  report << "  STATIC label targets: " << JoinExamples(targetCtx.staticTextTargets) << "\r\n";
  report << "  EDIT targets: " << JoinExamples(targetCtx.editTargets) << "\r\n";
  report << "  LISTBOX targets: " << JoinExamples(targetCtx.listTargets) << "\r\n";
  report << "  COMBOBOX targets: " << JoinExamples(targetCtx.comboTargets) << "\r\n";
  report << "  Checkbox/radio targets: " << JoinExamples(targetCtx.checkboxRadioTargets) << "\r\n";
  report << "  Group box targets: " << JoinExamples(targetCtx.groupBoxTargets) << "\r\n";
  report << "  Push button targets (theme-limited): " << JoinExamples(targetCtx.pushButtonTargets) << "\r\n";

  report << "\r\nNotes\r\n";
  report << "  WM_CTLCOLOR* preview hooks only affect controls that ask parent for colors (usually STATIC/EDIT/LISTBOX and some BUTTON cases).\r\n";
  report << "  Themed push buttons often ignore parent background brushes; use owner/custom draw or control-specific theming hooks to recolor those.\r\n";
  report << "  If PaintHints includes subclassed/owner-draw/uxtheme-enabled, prefer targeting that control path instead of global window text/background colors.\r\n";
  return report.str();
}

void DrawBorder(HDC dc, const RECT& rect, int thickness, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  if (!brush) return;

  RECT top{ rect.left, rect.top, rect.right, rect.top + thickness };
  RECT bottom{ rect.left, rect.bottom - thickness, rect.right, rect.bottom };
  RECT left{ rect.left, rect.top + thickness, rect.left + thickness, rect.bottom - thickness };
  RECT right{ rect.right - thickness, rect.top + thickness, rect.right, rect.bottom - thickness };

  FillRect(dc, &top, brush);
  FillRect(dc, &bottom, brush);
  FillRect(dc, &left, brush);
  FillRect(dc, &right, brush);

  DeleteObject(brush);
}

bool GetTargetFrameRect(HWND hwnd, RECT* outRect) {
  if (!hwnd || !outRect || !IsWindow(hwnd)) return false;

  HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, outRect, sizeof(*outRect));
  if (SUCCEEDED(hr)) {
    return true;
  }

  return GetWindowRect(hwnd, outRect) != FALSE;
}

LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_ERASEBKGND:
      return 1;

    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC dc = BeginPaint(hwnd, &ps);
      if (dc) {
        RECT client{};
        GetClientRect(hwnd, &client);

        HBRUSH keyBrush = CreateSolidBrush(kOverlayKeyColor);
        if (keyBrush) {
          FillRect(dc, &client, keyBrush);
          DeleteObject(keyBrush);
        }

        DrawBorder(dc, client, kBorderThickness, kHighlightColor);
      }
      EndPaint(hwnd, &ps);
      return 0;
    }
  }

  return DefWindowProc(hwnd, msg, wParam, lParam);
}

void EnsureOverlayWindow() {
  if (g_hwndOverlay && IsWindow(g_hwndOverlay)) return;

  WNDCLASSA wc{};
  wc.lpfnWndProc = OverlayWndProc;
  wc.hInstance = static_cast<HINSTANCE>(g_hInstance);
  wc.lpszClassName = kOverlayClassName;
  RegisterClassA(&wc);

  g_hwndOverlay = CreateWindowExA(
    WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    kOverlayClassName,
    "",
    WS_POPUP,
    0,
    0,
    0,
    0,
    nullptr,
    nullptr,
    static_cast<HINSTANCE>(g_hInstance),
    nullptr
  );

  if (g_hwndOverlay) {
    SetLayeredWindowAttributes(g_hwndOverlay, kOverlayKeyColor, 0, LWA_COLORKEY);
  }
}

void HideHighlight() {
  if (g_hwndHelper) {
    KillTimer(g_hwndHelper, IDT_HIGHLIGHT_TRACK);
  }
  g_highlightTarget = nullptr;

  if (g_hwndOverlay && IsWindow(g_hwndOverlay)) {
    ShowWindow(g_hwndOverlay, SW_HIDE);
  }
}

void UpdateHighlightOverlay() {
  if (!g_highlightTarget || !IsWindow(g_highlightTarget) || !IsWindowVisible(g_highlightTarget)) {
    HideHighlight();
    return;
  }

  RECT frame{};
  if (!GetTargetFrameRect(g_highlightTarget, &frame)) {
    HideHighlight();
    return;
  }

  const int width = frame.right - frame.left;
  const int height = frame.bottom - frame.top;
  if (width <= 0 || height <= 0) {
    HideHighlight();
    return;
  }

  EnsureOverlayWindow();
  if (!g_hwndOverlay) return;

  SetWindowPos(g_hwndOverlay, HWND_TOPMOST,
    frame.left, frame.top, width, height,
    SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(g_hwndOverlay, nullptr, TRUE);
}

void HighlightWindow(HWND hwnd) {
  if (!IsWindow(hwnd)) {
    HideHighlight();
    return;
  }

  g_highlightTarget = hwnd;
  if (g_hwndHelper) {
    SetTimer(g_hwndHelper, IDT_HIGHLIGHT_TRACK, 100, nullptr);
  }
  UpdateHighlightOverlay();
}

bool IsLikelyExtensionsMenu(const char* menuidstr) {
  if (!menuidstr || !*menuidstr) return false;

  const std::string value = ToLower(menuidstr);
  if (value == "main_extensions" || value == "main extensions") return true;
  return value.find("extensions") != std::string::npos && value.find("main") != std::string::npos;
}

DWORD GetReaperPid() {
  HWND mainReaper = g_rec && g_rec->hwnd_main ? g_rec->hwnd_main : FindWindowA("REAPERwnd", nullptr);
  if (!mainReaper) return 0;

  DWORD pid = 0;
  GetWindowThreadProcessId(mainReaper, &pid);
  return pid;
}

struct EnumCtx {
  DWORD pid = 0;
};

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
  auto* ctx = reinterpret_cast<EnumCtx*>(lParam);
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);

  if (pid != ctx->pid) return TRUE;
  if (!IsWindowVisible(hwnd)) return TRUE;

  char title[1024] = {};
  char cls[256] = {};
  GetWindowTextA(hwnd, title, sizeof(title));
  GetClassNameA(hwnd, cls, sizeof(cls));

  WindowEntry entry;
  entry.hwnd = hwnd;
  entry.title = title[0] ? title : "[Untitled Window]";
  entry.className = cls;
  g_entries.push_back(entry);
  return TRUE;
}

void RefreshEntries() {
  g_entries.clear();
  const DWORD pid = GetReaperPid();
  if (!pid) return;

  EnumCtx ctx;
  ctx.pid = pid;
  EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&ctx));
}

void PopulateListbox() {
  if (!g_hwndHelper) return;

  HWND listbox = GetDlgItem(g_hwndHelper, IDC_LIST);
  if (!listbox) return;

  SendMessage(listbox, LB_RESETCONTENT, 0, 0);
  RefreshEntries();

  for (size_t index = 0; index < g_entries.size(); ++index) {
    const auto& entry = g_entries[index];

    std::string line = entry.title + " | Class: " + entry.className + " | HWND: " + HwndToHex(entry.hwnd);
    LRESULT listIndex = SendMessageA(listbox, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
    if (listIndex >= 0) {
      SendMessage(listbox, LB_SETITEMDATA, static_cast<WPARAM>(listIndex), reinterpret_cast<LPARAM>(entry.hwnd));
    }
  }

  if (!g_entries.empty()) {
    SendMessage(listbox, LB_SETCURSEL, 0, 0);
    HighlightWindow(g_entries[0].hwnd);
  } else {
    HideHighlight();
  }
}

void IdentifyWindow(HWND hwnd) {
  if (!IsWindow(hwnd)) return;
  HighlightWindow(hwnd);
}

HWND GetSelectedWindowHandle() {
  if (!g_hwndHelper) return nullptr;

  HWND listbox = GetDlgItem(g_hwndHelper, IDC_LIST);
  if (!listbox) return nullptr;

  LRESULT sel = SendMessage(listbox, LB_GETCURSEL, 0, 0);
  if (sel == LB_ERR) return nullptr;

  LRESULT data = SendMessage(listbox, LB_GETITEMDATA, static_cast<WPARAM>(sel), 0);
  if (data == LB_ERR) return nullptr;

  return reinterpret_cast<HWND>(data);
}

std::string GetWindowTextStdString(HWND hwnd) {
  if (!hwnd) return {};

  int len = GetWindowTextLengthA(hwnd);
  if (len <= 0) return {};

  std::string text;
  text.resize(static_cast<size_t>(len) + 1);
  GetWindowTextA(hwnd, &text[0], len + 1);
  text.resize(static_cast<size_t>(len));
  return text;
}

void SetPreviewEditorsFromTarget(HWND target) {
  if (!g_hwndPreviewWinBgEdit || !g_hwndPreviewWinTextEdit || !g_hwndPreviewBtnBgEdit || !g_hwndPreviewBtnTextEdit ||
      !g_hwndPreviewEditBgEdit || !g_hwndPreviewEditTextEdit || !g_hwndPreviewListBgEdit || !g_hwndPreviewListTextEdit ||
      !g_hwndPreviewStaticTextEdit || !g_hwndPreviewCheckTextEdit || !g_hwndPreviewGroupTextEdit) {
    return;
  }

  auto it = g_previewStates.find(target);
  if (it != g_previewStates.end()) {
    SetWindowTextA(g_hwndPreviewWinBgEdit, ColorRefToHex(it->second.windowBgColor).c_str());
    SetWindowTextA(g_hwndPreviewWinTextEdit, ColorRefToHex(it->second.windowTextColor).c_str());
    SetWindowTextA(g_hwndPreviewBtnBgEdit, ColorRefToHex(it->second.buttonBgColor).c_str());
    SetWindowTextA(g_hwndPreviewBtnTextEdit, ColorRefToHex(it->second.buttonTextColor).c_str());
    SetWindowTextA(g_hwndPreviewEditBgEdit, ColorRefToHex(it->second.editBgColor).c_str());
    SetWindowTextA(g_hwndPreviewEditTextEdit, ColorRefToHex(it->second.editTextColor).c_str());
    SetWindowTextA(g_hwndPreviewListBgEdit, ColorRefToHex(it->second.listBgColor).c_str());
    SetWindowTextA(g_hwndPreviewListTextEdit, ColorRefToHex(it->second.listTextColor).c_str());
    SetWindowTextA(g_hwndPreviewStaticTextEdit, ColorRefToHex(it->second.staticTextColor).c_str());
    SetWindowTextA(g_hwndPreviewCheckTextEdit, ColorRefToHex(it->second.checkboxTextColor).c_str());
    SetWindowTextA(g_hwndPreviewGroupTextEdit, ColorRefToHex(it->second.groupBoxTextColor).c_str());
    return;
  }

  SetWindowTextA(g_hwndPreviewWinBgEdit, "#282828");
  SetWindowTextA(g_hwndPreviewWinTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewBtnBgEdit, "#505050");
  SetWindowTextA(g_hwndPreviewBtnTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewEditBgEdit, "#1E1E1E");
  SetWindowTextA(g_hwndPreviewEditTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewListBgEdit, "#141414");
  SetWindowTextA(g_hwndPreviewListTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewStaticTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewCheckTextEdit, "#FFFFFF");
  SetWindowTextA(g_hwndPreviewGroupTextEdit, "#FFFFFF");
}

void ApplyPreviewFromInspectorInputs(HWND inspectorHwnd) {
  if (!IsWindow(g_inspectorTarget)) {
    MessageBoxA(inspectorHwnd, "Selected target window is no longer valid.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

  COLORREF windowBgColor = 0;
  COLORREF windowTextColor = 0;
  COLORREF buttonBgColor = 0;
  COLORREF buttonTextColor = 0;
  COLORREF editBgColor = 0;
  COLORREF editTextColor = 0;
  COLORREF listBgColor = 0;
  COLORREF listTextColor = 0;
  COLORREF staticTextColor = 0;
  COLORREF checkboxTextColor = 0;
  COLORREF groupBoxTextColor = 0;

  std::string windowBgText = GetWindowTextStdString(g_hwndPreviewWinBgEdit);
  std::string windowTextText = GetWindowTextStdString(g_hwndPreviewWinTextEdit);
  std::string buttonBgText = GetWindowTextStdString(g_hwndPreviewBtnBgEdit);
  std::string buttonTextText = GetWindowTextStdString(g_hwndPreviewBtnTextEdit);
  std::string editBgText = GetWindowTextStdString(g_hwndPreviewEditBgEdit);
  std::string editTextText = GetWindowTextStdString(g_hwndPreviewEditTextEdit);
  std::string listBgText = GetWindowTextStdString(g_hwndPreviewListBgEdit);
  std::string listTextText = GetWindowTextStdString(g_hwndPreviewListTextEdit);
  std::string staticText = GetWindowTextStdString(g_hwndPreviewStaticTextEdit);
  std::string checkboxText = GetWindowTextStdString(g_hwndPreviewCheckTextEdit);
  std::string groupboxText = GetWindowTextStdString(g_hwndPreviewGroupTextEdit);

  if (!ParseHexColor(windowBgText, &windowBgColor) ||
      !ParseHexColor(windowTextText, &windowTextColor) ||
      !ParseHexColor(buttonBgText, &buttonBgColor) ||
      !ParseHexColor(buttonTextText, &buttonTextColor) ||
      !ParseHexColor(editBgText, &editBgColor) ||
      !ParseHexColor(editTextText, &editTextColor) ||
      !ParseHexColor(listBgText, &listBgColor) ||
      !ParseHexColor(listTextText, &listTextColor) ||
      !ParseHexColor(staticText, &staticTextColor) ||
      !ParseHexColor(checkboxText, &checkboxTextColor) ||
      !ParseHexColor(groupboxText, &groupBoxTextColor)) {
    MessageBoxA(inspectorHwnd, "Enter colors as #RRGGBB (for example #FF00FF).", "Invalid Color", MB_ICONWARNING | MB_OK);
    return;
  }

  PreviewColorPack colors;
  colors.windowBgColor = windowBgColor;
  colors.windowTextColor = windowTextColor;
  colors.buttonBgColor = buttonBgColor;
  colors.buttonTextColor = buttonTextColor;
  colors.editBgColor = editBgColor;
  colors.editTextColor = editTextColor;
  colors.listBgColor = listBgColor;
  colors.listTextColor = listTextColor;
  colors.staticTextColor = staticTextColor;
  colors.checkboxTextColor = checkboxTextColor;
  colors.groupBoxTextColor = groupBoxTextColor;

  if (!ApplyPreview(g_inspectorTarget,
      colors.windowBgColor,
      colors.windowTextColor,
      colors.buttonBgColor,
      colors.buttonTextColor,
      colors.editBgColor,
      colors.editTextColor,
      colors.listBgColor,
      colors.listTextColor,
      colors.staticTextColor,
      colors.checkboxTextColor,
      colors.groupBoxTextColor)) {
    MessageBoxA(inspectorHwnd, "Could not apply preview to this window.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

  ApplyPreviewToPaneTargets(g_inspectorTarget, colors);

  if (g_hwndInspectorText && IsWindow(g_hwndInspectorText)) {
    std::string report = BuildStyleReport(g_inspectorTarget);
    SetWindowTextA(g_hwndInspectorText, report.c_str());
  }
}

void ClearPreviewFromInspector(HWND inspectorHwnd) {
  if (!IsWindow(g_inspectorTarget)) {
    MessageBoxA(inspectorHwnd, "Selected target window is no longer valid.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

  RemovePreview(g_inspectorTarget);
  ClearPreviewFromPaneTargets(g_inspectorTarget);
  SetPreviewEditorsFromTarget(g_inspectorTarget);
  if (g_hwndInspectorText && IsWindow(g_hwndInspectorText)) {
    std::string report = BuildStyleReport(g_inspectorTarget);
    SetWindowTextA(g_hwndInspectorText, report.c_str());
  }
}

LRESULT CALLBACK InspectorWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_CREATE: {
      g_hwndPreviewWinBgLabel = CreateWindowExA(0, "STATIC", "Window BG (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 10, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_WIN_BG_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewWinBgEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#282828", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 8, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_WIN_BG_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewWinTextLabel = CreateWindowExA(0, "STATIC", "Window Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 40, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_WIN_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewWinTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 38, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_WIN_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewBtnBgLabel = CreateWindowExA(0, "STATIC", "Button BG (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 70, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_BTN_BG_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewBtnBgEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#505050", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 68, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_BTN_BG_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewBtnTextLabel = CreateWindowExA(0, "STATIC", "Button Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 100, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_BTN_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewBtnTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 98, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_BTN_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewEditBgLabel = CreateWindowExA(0, "STATIC", "Edit BG (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        320, 10, 160, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_EDIT_BG_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewEditBgEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#1E1E1E", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        482, 8, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_EDIT_BG_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewEditTextLabel = CreateWindowExA(0, "STATIC", "Edit Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        320, 40, 160, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_EDIT_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewEditTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        482, 38, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_EDIT_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewListBgLabel = CreateWindowExA(0, "STATIC", "List BG (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        320, 70, 160, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_LIST_BG_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewListBgEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#141414", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        482, 68, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_LIST_BG_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewListTextLabel = CreateWindowExA(0, "STATIC", "List Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        320, 100, 160, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_LIST_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewListTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        482, 98, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_LIST_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewStaticTextLabel = CreateWindowExA(0, "STATIC", "Static Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        320, 130, 160, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_STATIC_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewStaticTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        482, 128, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_STATIC_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewCheckTextLabel = CreateWindowExA(0, "STATIC", "Check/Radio Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 130, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_CHECK_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewCheckTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 128, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_CHECK_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewGroupTextLabel = CreateWindowExA(0, "STATIC", "Group Box Text (#RRGGBB):", WS_CHILD | WS_VISIBLE,
        10, 160, 170, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_GROUP_TEXT_LABEL)), static_cast<HINSTANCE>(g_hInstance), nullptr);
      g_hwndPreviewGroupTextEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "#FFFFFF", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        182, 158, 110, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_GROUP_TEXT_EDIT)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewApplyButton = CreateWindowExA(0, "BUTTON", "Apply Preview", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        620, 38, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_APPLY)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewClearButton = CreateWindowExA(0, "BUTTON", "Clear Preview", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        760, 38, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_CLEAR)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewUseWindowsDarkButton = CreateWindowExA(0, "BUTTON", "Use Windows Dark", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        620, 76, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_USE_WINDOWS_DARK)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewToggleTitlebarDarkButton = CreateWindowExA(0, "BUTTON", "Toggle Titlebar Dark", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        760, 76, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_TOGGLE_TITLEBAR_DARK)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndInspectorText = CreateWindowExA(
        WS_EX_CLIENTEDGE,
        "EDIT",
        "",
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL | ES_READONLY,
        10,
        450,
        845,
        200,
        hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_INSPECTOR_TEXT)),
        static_cast<HINSTANCE>(g_hInstance),
        nullptr
      );
      return 0;
    }

    case WM_GETMINMAXINFO: {
      MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam);
      if (info) {
        info->ptMinTrackSize.x = 760;
        info->ptMinTrackSize.y = 620;
      }
      return 0;
    }

    case WM_SIZE: {
      int width = LOWORD(lParam);
      int height = HIWORD(lParam);

      const int margin = 10;
      const int labelW = 165;
      const int editW = 105;
      const int rowH = 24;
      const int rowGap = 8;
      const int leftColX = margin;
      const int leftEditX = leftColX + labelW;
      const int rightColX = 320;
      const int rightEditX = rightColX + labelW;

      const int r1 = 10;
      const int r2 = r1 + rowH + rowGap;
      const int r3 = r2 + rowH + rowGap;
      const int r4 = r3 + rowH + rowGap;
      const int r5 = r4 + rowH + rowGap;
      const int r6 = r5 + rowH + rowGap;

      if (g_hwndPreviewWinBgLabel) MoveWindow(g_hwndPreviewWinBgLabel, leftColX, r1 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewWinBgEdit) MoveWindow(g_hwndPreviewWinBgEdit, leftEditX, r1, editW, rowH, TRUE);
      if (g_hwndPreviewWinTextLabel) MoveWindow(g_hwndPreviewWinTextLabel, leftColX, r2 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewWinTextEdit) MoveWindow(g_hwndPreviewWinTextEdit, leftEditX, r2, editW, rowH, TRUE);
      if (g_hwndPreviewBtnBgLabel) MoveWindow(g_hwndPreviewBtnBgLabel, leftColX, r3 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewBtnBgEdit) MoveWindow(g_hwndPreviewBtnBgEdit, leftEditX, r3, editW, rowH, TRUE);
      if (g_hwndPreviewBtnTextLabel) MoveWindow(g_hwndPreviewBtnTextLabel, leftColX, r4 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewBtnTextEdit) MoveWindow(g_hwndPreviewBtnTextEdit, leftEditX, r4, editW, rowH, TRUE);
      if (g_hwndPreviewCheckTextLabel) MoveWindow(g_hwndPreviewCheckTextLabel, leftColX, r5 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewCheckTextEdit) MoveWindow(g_hwndPreviewCheckTextEdit, leftEditX, r5, editW, rowH, TRUE);
      if (g_hwndPreviewGroupTextLabel) MoveWindow(g_hwndPreviewGroupTextLabel, leftColX, r6 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewGroupTextEdit) MoveWindow(g_hwndPreviewGroupTextEdit, leftEditX, r6, editW, rowH, TRUE);

      if (g_hwndPreviewEditBgLabel) MoveWindow(g_hwndPreviewEditBgLabel, rightColX, r1 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewEditBgEdit) MoveWindow(g_hwndPreviewEditBgEdit, rightEditX, r1, editW, rowH, TRUE);
      if (g_hwndPreviewEditTextLabel) MoveWindow(g_hwndPreviewEditTextLabel, rightColX, r2 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewEditTextEdit) MoveWindow(g_hwndPreviewEditTextEdit, rightEditX, r2, editW, rowH, TRUE);
      if (g_hwndPreviewListBgLabel) MoveWindow(g_hwndPreviewListBgLabel, rightColX, r3 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewListBgEdit) MoveWindow(g_hwndPreviewListBgEdit, rightEditX, r3, editW, rowH, TRUE);
      if (g_hwndPreviewListTextLabel) MoveWindow(g_hwndPreviewListTextLabel, rightColX, r4 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewListTextEdit) MoveWindow(g_hwndPreviewListTextEdit, rightEditX, r4, editW, rowH, TRUE);
      if (g_hwndPreviewStaticTextLabel) MoveWindow(g_hwndPreviewStaticTextLabel, rightColX, r5 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewStaticTextEdit) MoveWindow(g_hwndPreviewStaticTextEdit, rightEditX, r5, editW, rowH, TRUE);

      const int buttonY = r6 + rowH + rowGap + 8;
      const int btnW = 130;
      const int btnH = 30;
      const int clearX = max(rightEditX, width - margin - btnW);
      const int applyX = max(leftEditX, clearX - 10 - btnW);
      const int buttonY2 = buttonY + btnH + 6;

      if (g_hwndPreviewApplyButton) MoveWindow(g_hwndPreviewApplyButton, applyX, buttonY, btnW, btnH, TRUE);
      if (g_hwndPreviewClearButton) MoveWindow(g_hwndPreviewClearButton, clearX, buttonY, btnW, btnH, TRUE);
      if (g_hwndPreviewUseWindowsDarkButton) MoveWindow(g_hwndPreviewUseWindowsDarkButton, applyX, buttonY2, btnW, btnH, TRUE);
      if (g_hwndPreviewToggleTitlebarDarkButton) MoveWindow(g_hwndPreviewToggleTitlebarDarkButton, clearX, buttonY2, btnW, btnH, TRUE);

      int paneY = (height * 2) / 3;
      if (paneY < buttonY2 + btnH + 16) {
        paneY = buttonY2 + btnH + 16;
      }

      if (g_hwndInspectorText && IsWindow(g_hwndInspectorText)) {
        MoveWindow(g_hwndInspectorText, 10, paneY, max(100, width - 20), max(100, height - paneY - 10), TRUE);
      }
      return 0;
    }

    case WM_COMMAND: {
      const int controlId = LOWORD(wParam);
      if (controlId == IDC_PREVIEW_APPLY) {
        ApplyPreviewFromInspectorInputs(hwnd);
        return 0;
      }
      if (controlId == IDC_PREVIEW_CLEAR) {
        ClearPreviewFromInspector(hwnd);
        return 0;
      }
      if (controlId == IDC_PREVIEW_USE_WINDOWS_DARK) {
        ApplyWindowsDarkPresetFromInspector(hwnd);
        return 0;
      }
      if (controlId == IDC_PREVIEW_TOGGLE_TITLEBAR_DARK) {
        ToggleTitleBarDarkModeFromInspector(hwnd);
        return 0;
      }
      break;
    }

    case WM_DESTROY:
      g_hwndInspectorText = nullptr;
      g_hwndPreviewWinBgLabel = nullptr;
      g_hwndPreviewWinBgEdit = nullptr;
      g_hwndPreviewWinTextLabel = nullptr;
      g_hwndPreviewWinTextEdit = nullptr;
      g_hwndPreviewBtnBgLabel = nullptr;
      g_hwndPreviewBtnBgEdit = nullptr;
      g_hwndPreviewBtnTextLabel = nullptr;
      g_hwndPreviewBtnTextEdit = nullptr;
      g_hwndPreviewEditBgLabel = nullptr;
      g_hwndPreviewEditBgEdit = nullptr;
      g_hwndPreviewEditTextLabel = nullptr;
      g_hwndPreviewEditTextEdit = nullptr;
      g_hwndPreviewListBgLabel = nullptr;
      g_hwndPreviewListBgEdit = nullptr;
      g_hwndPreviewListTextLabel = nullptr;
      g_hwndPreviewListTextEdit = nullptr;
      g_hwndPreviewStaticTextLabel = nullptr;
      g_hwndPreviewStaticTextEdit = nullptr;
      g_hwndPreviewCheckTextLabel = nullptr;
      g_hwndPreviewCheckTextEdit = nullptr;
      g_hwndPreviewGroupTextLabel = nullptr;
      g_hwndPreviewGroupTextEdit = nullptr;
      g_hwndPreviewApplyButton = nullptr;
      g_hwndPreviewClearButton = nullptr;
      g_hwndPreviewUseWindowsDarkButton = nullptr;
      g_hwndPreviewToggleTitlebarDarkButton = nullptr;
      g_hwndInspector = nullptr;
      g_inspectorTarget = nullptr;
      return 0;
  }

  return DefWindowProc(hwnd, msg, wParam, lParam);
}

void ShowStyleInspector(HWND target) {
  if (!IsWindow(target)) return;

  g_inspectorTarget = target;

  if (!g_hwndInspector || !IsWindow(g_hwndInspector)) {
    WNDCLASSA wc{};
    wc.lpfnWndProc = InspectorWndProc;
    wc.hInstance = static_cast<HINSTANCE>(g_hInstance);
    wc.lpszClassName = kInspectorClassName;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassA(&wc);

    g_hwndInspector = CreateWindowExA(
      WS_EX_APPWINDOW,
      kInspectorClassName,
      "Window Style Inspector",
      WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT,
      CW_USEDEFAULT,
      900,
      680,
      g_hwndHelper,
      nullptr,
      static_cast<HINSTANCE>(g_hInstance),
      nullptr
    );
  }

  if (g_hwndInspectorText && IsWindow(g_hwndInspectorText)) {
    std::string report = BuildStyleReport(target);
    SetWindowTextA(g_hwndInspectorText, report.c_str());
  }

  SetPreviewEditorsFromTarget(target);

  if (g_hwndInspector && IsWindow(g_hwndInspector)) {
    std::string inspectorTitle = "Window Style Inspector - " + HwndToHex(target);
    SetWindowTextA(g_hwndInspector, inspectorTitle.c_str());
    ShowWindow(g_hwndInspector, SW_SHOW);
    BringWindowToTop(g_hwndInspector);
    SetForegroundWindow(g_hwndInspector);
  }
}

LRESULT CALLBACK HelperWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_CREATE: {
      CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
        12, 12, 760, 300, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LIST)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      CreateWindowExA(0, "BUTTON", "Refresh", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        12, 324, 100, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_REFRESH)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      CreateWindowExA(0, "BUTTON", "Identify", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        120, 324, 100, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_IDENTIFY)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      CreateWindowExA(0, "BUTTON", "Close", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        672, 324, 100, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CLOSE)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      PostMessage(hwnd, WM_APP + 1, 0, 0);
      return 0;
    }

    case WM_APP + 1:
      PopulateListbox();
      return 0;

    case WM_TIMER:
      if (wParam == IDT_HIGHLIGHT_TRACK) {
        UpdateHighlightOverlay();
        return 0;
      }
      break;

    case WM_COMMAND: {
      const int controlId = LOWORD(wParam);
      const int notifyCode = HIWORD(wParam);

      if (controlId == IDC_REFRESH) {
        PopulateListbox();
        return 0;
      }

      if (controlId == IDC_IDENTIFY) {
        HWND selected = GetSelectedWindowHandle();
        IdentifyWindow(selected);
        return 0;
      }

      if (controlId == IDC_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
      }

      if (controlId == IDC_LIST && notifyCode == LBN_DBLCLK) {
        HWND selected = GetSelectedWindowHandle();
        HighlightWindow(selected);
        ShowStyleInspector(selected);
        return 0;
      }

      if (controlId == IDC_LIST && notifyCode == LBN_SELCHANGE) {
        HWND selected = GetSelectedWindowHandle();
        HighlightWindow(selected);
        return 0;
      }

      break;
    }

    case WM_DESTROY:
      HideHighlight();
      g_hwndHelper = nullptr;
      return 0;
  }

  return DefWindowProc(hwnd, msg, wParam, lParam);
}

void ShowOrActivateHelperWindow() {
  if (g_hwndHelper && IsWindow(g_hwndHelper)) {
    ShowWindow(g_hwndHelper, SW_SHOW);
    SetForegroundWindow(g_hwndHelper);
    PopulateListbox();
    return;
  }

  WNDCLASSA wc{};
  wc.lpfnWndProc = HelperWndProc;
  wc.hInstance = static_cast<HINSTANCE>(g_hInstance);
  wc.lpszClassName = kWindowClassName;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  RegisterClassA(&wc);

  g_hwndHelper = CreateWindowExA(
    WS_EX_APPWINDOW,
    kWindowClassName,
    "REAPER UI Helper",
    WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    800,
    420,
    g_rec ? g_rec->hwnd_main : nullptr,
    nullptr,
    static_cast<HINSTANCE>(g_hInstance),
    nullptr
  );

  ShowWindow(g_hwndHelper, SW_SHOW);
  UpdateWindow(g_hwndHelper);
}

bool HookCommand2(KbdSectionInfo* sec, int command, int val, int val2, int relmode, HWND hwnd) {
  if (command != g_commandId) return false;
  ShowOrActivateHelperWindow();
  return true;
}

void MenuHook(const char* menuidstr, void* menu, int flag) {
  if (flag != 0) return;
  if (!IsLikelyExtensionsMenu(menuidstr)) return;

  HMENU parent = reinterpret_cast<HMENU>(menu);
  if (!parent || !g_commandId) return;

  HMENU sub = CreatePopupMenu();
  AppendMenuA(sub, MF_STRING, static_cast<UINT_PTR>(g_commandId), kActionDesc);
  AppendMenuA(parent, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), kMenuFolder);
}

void RegisterActionAndMenu() {
  if (!g_rec || g_commandId != 0) return;

  g_commandId = g_rec->Register("command_id", reinterpret_cast<void*>(const_cast<char*>(kActionId)));
  if (!g_commandId) return;

  g_actionReg.accel.fVirt = FVIRTKEY;
  g_actionReg.accel.key = 0;
  g_actionReg.accel.cmd = static_cast<WORD>(g_commandId);
  g_actionReg.desc = kActionDesc;

  g_rec->Register("gaccel", &g_actionReg);
  g_rec->Register("hookcommand2", reinterpret_cast<void*>(HookCommand2));
  g_rec->Register("hookcustommenu", reinterpret_cast<void*>(MenuHook));
  g_menuInstalled = true;

  if (AddExtensionsMainMenu) {
    AddExtensionsMainMenu();
  }
}

void UnregisterActionAndMenu() {
  if (!g_rec) return;

  if (g_hwndHelper && IsWindow(g_hwndHelper)) {
    DestroyWindow(g_hwndHelper);
    g_hwndHelper = nullptr;
  }

  if (g_hwndOverlay && IsWindow(g_hwndOverlay)) {
    DestroyWindow(g_hwndOverlay);
    g_hwndOverlay = nullptr;
  }

  if (g_hwndInspector && IsWindow(g_hwndInspector)) {
    DestroyWindow(g_hwndInspector);
    g_hwndInspector = nullptr;
    g_hwndInspectorText = nullptr;
    g_inspectorTarget = nullptr;
  }

  UnregisterClassA(kWindowClassName, static_cast<HINSTANCE>(g_hInstance));
  UnregisterClassA(kOverlayClassName, static_cast<HINSTANCE>(g_hInstance));
  UnregisterClassA(kInspectorClassName, static_cast<HINSTANCE>(g_hInstance));

  if (g_menuInstalled) {
    g_rec->Register("-hookcustommenu", reinterpret_cast<void*>(MenuHook));
    g_rec->Register("-hookcommand2", reinterpret_cast<void*>(HookCommand2));
    g_rec->Register("-gaccel", &g_actionReg);
    g_menuInstalled = false;
  }

  g_commandId = 0;
}
} // namespace

extern "C" {
REAPER_PLUGIN_DLL_EXPORT int REAPER_PLUGIN_ENTRYPOINT(REAPER_PLUGIN_HINSTANCE hInstance, reaper_plugin_info_t* rec) {
  if (!rec) {
    UnregisterActionAndMenu();
    g_rec = nullptr;
    g_hInstance = nullptr;
    return 0;
  }

  if (rec->caller_version != REAPER_PLUGIN_VERSION || !rec->GetFunc || !rec->Register) {
    return 0;
  }

  g_hInstance = hInstance;
  g_rec = rec;

  if (REAPERAPI_LoadAPI(rec->GetFunc) != 0) {
    return 0;
  }

  RegisterActionAndMenu();
  return 1;
}
}
