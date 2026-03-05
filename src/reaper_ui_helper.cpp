#include <windows.h>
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
HWND g_hwndPreviewApplyButton = nullptr;
HWND g_hwndPreviewClearButton = nullptr;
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

      if (msg == WM_CTLCOLORBTN) {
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
  COLORREF listTextColor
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

  report << "\r\nNotes\r\n";
  report << "  Values above are retrievable Win32 properties; owner-drawn/custom themed controls may paint different runtime colors.\r\n";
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
      !g_hwndPreviewEditBgEdit || !g_hwndPreviewEditTextEdit || !g_hwndPreviewListBgEdit || !g_hwndPreviewListTextEdit) {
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

  std::string windowBgText = GetWindowTextStdString(g_hwndPreviewWinBgEdit);
  std::string windowTextText = GetWindowTextStdString(g_hwndPreviewWinTextEdit);
  std::string buttonBgText = GetWindowTextStdString(g_hwndPreviewBtnBgEdit);
  std::string buttonTextText = GetWindowTextStdString(g_hwndPreviewBtnTextEdit);
  std::string editBgText = GetWindowTextStdString(g_hwndPreviewEditBgEdit);
  std::string editTextText = GetWindowTextStdString(g_hwndPreviewEditTextEdit);
  std::string listBgText = GetWindowTextStdString(g_hwndPreviewListBgEdit);
  std::string listTextText = GetWindowTextStdString(g_hwndPreviewListTextEdit);

  if (!ParseHexColor(windowBgText, &windowBgColor) ||
      !ParseHexColor(windowTextText, &windowTextColor) ||
      !ParseHexColor(buttonBgText, &buttonBgColor) ||
      !ParseHexColor(buttonTextText, &buttonTextColor) ||
      !ParseHexColor(editBgText, &editBgColor) ||
      !ParseHexColor(editTextText, &editTextColor) ||
      !ParseHexColor(listBgText, &listBgColor) ||
      !ParseHexColor(listTextText, &listTextColor)) {
    MessageBoxA(inspectorHwnd, "Enter colors as #RRGGBB (for example #FF00FF).", "Invalid Color", MB_ICONWARNING | MB_OK);
    return;
  }

  if (!ApplyPreview(g_inspectorTarget,
      windowBgColor,
      windowTextColor,
      buttonBgColor,
      buttonTextColor,
      editBgColor,
      editTextColor,
      listBgColor,
      listTextColor)) {
    MessageBoxA(inspectorHwnd, "Could not apply preview to this window.", "UI Helper", MB_ICONWARNING | MB_OK);
    return;
  }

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

      g_hwndPreviewApplyButton = CreateWindowExA(0, "BUTTON", "Apply Preview", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        620, 38, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_APPLY)), static_cast<HINSTANCE>(g_hInstance), nullptr);

      g_hwndPreviewClearButton = CreateWindowExA(0, "BUTTON", "Clear Preview", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        760, 38, 130, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_PREVIEW_CLEAR)), static_cast<HINSTANCE>(g_hInstance), nullptr);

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

      if (g_hwndPreviewWinBgLabel) MoveWindow(g_hwndPreviewWinBgLabel, leftColX, r1 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewWinBgEdit) MoveWindow(g_hwndPreviewWinBgEdit, leftEditX, r1, editW, rowH, TRUE);
      if (g_hwndPreviewWinTextLabel) MoveWindow(g_hwndPreviewWinTextLabel, leftColX, r2 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewWinTextEdit) MoveWindow(g_hwndPreviewWinTextEdit, leftEditX, r2, editW, rowH, TRUE);
      if (g_hwndPreviewBtnBgLabel) MoveWindow(g_hwndPreviewBtnBgLabel, leftColX, r3 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewBtnBgEdit) MoveWindow(g_hwndPreviewBtnBgEdit, leftEditX, r3, editW, rowH, TRUE);
      if (g_hwndPreviewBtnTextLabel) MoveWindow(g_hwndPreviewBtnTextLabel, leftColX, r4 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewBtnTextEdit) MoveWindow(g_hwndPreviewBtnTextEdit, leftEditX, r4, editW, rowH, TRUE);

      if (g_hwndPreviewEditBgLabel) MoveWindow(g_hwndPreviewEditBgLabel, rightColX, r1 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewEditBgEdit) MoveWindow(g_hwndPreviewEditBgEdit, rightEditX, r1, editW, rowH, TRUE);
      if (g_hwndPreviewEditTextLabel) MoveWindow(g_hwndPreviewEditTextLabel, rightColX, r2 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewEditTextEdit) MoveWindow(g_hwndPreviewEditTextEdit, rightEditX, r2, editW, rowH, TRUE);
      if (g_hwndPreviewListBgLabel) MoveWindow(g_hwndPreviewListBgLabel, rightColX, r3 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewListBgEdit) MoveWindow(g_hwndPreviewListBgEdit, rightEditX, r3, editW, rowH, TRUE);
      if (g_hwndPreviewListTextLabel) MoveWindow(g_hwndPreviewListTextLabel, rightColX, r4 + 3, labelW, rowH, TRUE);
      if (g_hwndPreviewListTextEdit) MoveWindow(g_hwndPreviewListTextEdit, rightEditX, r4, editW, rowH, TRUE);

      const int buttonY = r4 + rowH + rowGap + 8;
      const int btnW = 130;
      const int btnH = 30;
      const int clearX = max(rightEditX, width - margin - btnW);
      const int applyX = max(leftEditX, clearX - 10 - btnW);

      if (g_hwndPreviewApplyButton) MoveWindow(g_hwndPreviewApplyButton, applyX, buttonY, btnW, btnH, TRUE);
      if (g_hwndPreviewClearButton) MoveWindow(g_hwndPreviewClearButton, clearX, buttonY, btnW, btnH, TRUE);

      int paneY = (height * 2) / 3;
      if (paneY < buttonY + btnH + 16) {
        paneY = buttonY + btnH + 16;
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
      g_hwndPreviewApplyButton = nullptr;
      g_hwndPreviewClearButton = nullptr;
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
