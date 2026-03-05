#include <iostream>
#include <windows.h>
#include <dwmapi.h>
#include <string>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")

std::string ColorRefToHex(COLORREF color) {
    std::ostringstream output;
    output << "#"
           << std::uppercase << std::hex << std::setfill('0')
           << std::setw(2) << static_cast<int>(GetRValue(color))
           << std::setw(2) << static_cast<int>(GetGValue(color))
           << std::setw(2) << static_cast<int>(GetBValue(color));
    return output.str();
}

std::string DescribeClassBackgroundBrush(HWND hWnd) {
    ULONG_PTR rawBrush = GetClassLongPtr(hWnd, GCLP_HBRBACKGROUND);
    if (!rawBrush) {
        return "none";
    }

    if (rawBrush <= static_cast<ULONG_PTR>(COLOR_MENUBAR + 1)) {
        int sysColorIndex = static_cast<int>(rawBrush) - 1;
        COLORREF color = GetSysColor(sysColorIndex);
        return "SystemColor[" + std::to_string(sysColorIndex) + "] " + ColorRefToHex(color);
    }

    LOGBRUSH brushInfo{};
    if (GetObject(reinterpret_cast<HBRUSH>(rawBrush), sizeof(brushInfo), &brushInfo) == sizeof(brushInfo)) {
        if (brushInfo.lbStyle == BS_SOLID) {
            return "SolidBrush " + ColorRefToHex(brushInfo.lbColor);
        }
        return "Brush style=" + std::to_string(brushInfo.lbStyle);
    }

    return "Custom brush handle=" + std::to_string(rawBrush);
}

std::string DescribeDwmColor(HWND hWnd, DWORD attribute) {
    COLORREF color = 0;
    HRESULT result = DwmGetWindowAttribute(hWnd, attribute, &color, sizeof(color));
    if (FAILED(result)) {
        return "n/a";
    }
    return ColorRefToHex(color);
}

// Structure to pass data to the callback function
struct ReaperSearchData {
    DWORD targetPID;
    int windowCount;
};

// This Callback function is executed for every single window found on the desktop
BOOL CALLBACK EnumWindowsProc(HWND hWnd, LPARAM lParam) {
    ReaperSearchData* data = (ReaperSearchData*)lParam;
    DWORD windowPID = 0;

    // 1. Get the Process ID (PID) of the current window being inspected
    GetWindowThreadProcessId(hWnd, &windowPID);

    // 2. Check if this window belongs to our REAPER process and is currently visible
    if (windowPID == data->targetPID && IsWindowVisible(hWnd)) {
        char windowTitle[1024];
        char className[1024];

        GetWindowTextA(hWnd, windowTitle, sizeof(windowTitle));
        GetClassNameA(hWnd, className, sizeof(className));

        std::string title = windowTitle;
        if (title.empty()) title = "[Untitled Window]";

        // 3. Identify the Color Picker (Usually class #32770)
        std::string cls = className;
        if (cls == "#32770") {
            std::cout << ">>> DIALOG DETECTED (Likely Color Picker): " << title << std::endl;
        } else {
            std::cout << "Found Window: " << title << std::endl;
        }

        LONG_PTR style = GetWindowLongPtr(hWnd, GWL_STYLE);
        LONG_PTR exStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
        std::string classBackground = DescribeClassBackgroundBrush(hWnd);
        std::string systemWindowTextColor = ColorRefToHex(GetSysColor(COLOR_WINDOWTEXT));
        std::string dwmCaptionColor = DescribeDwmColor(hWnd, DWMWA_CAPTION_COLOR);
        std::string dwmTextColor = DescribeDwmColor(hWnd, DWMWA_TEXT_COLOR);
        std::string dwmBorderColor = DescribeDwmColor(hWnd, DWMWA_BORDER_COLOR);

        std::cout << "    HWND: " << hWnd << " | Class: " << className << std::endl;
        std::cout << "    Style: 0x" << std::hex << style << " | ExStyle: 0x" << exStyle << std::dec << std::endl;
        std::cout << "    Class background: " << classBackground << std::endl;
        std::cout << "    System text color (default): " << systemWindowTextColor << std::endl;
        std::cout << "    DWM Caption/Text/Border: " << dwmCaptionColor << " / " << dwmTextColor << " / " << dwmBorderColor << std::endl;
        std::cout << "----------------------------------------------------" << std::endl;
        
        data->windowCount++;
    }

    return TRUE; // Continue searching
}

int main() {
    // A. Find the main REAPER window using its unique Window Class
    // This is more reliable than searching for the title "REAPER v6.x"
    HWND mainREAPER = FindWindowA("REAPERwnd", NULL);

    if (!mainREAPER) {
        std::cout << "Error: REAPER is not running." << std::endl;
        return 1;
    }

    // B. Get the "Master PID" from the main window
    DWORD reaperPID = 0;
    GetWindowThreadProcessId(mainREAPER, &reaperPID);

    std::cout << "Target Process: REAPER (PID: " << reaperPID << ")" << std::endl;
    std::cout << "Scanning for all associated windows and dialogs..." << std::endl;
    std::cout << "====================================================" << std::endl;

    // C. Start the enumeration (The DNA-test for every window)
    ReaperSearchData searchInfo;
    searchInfo.targetPID = reaperPID;
    searchInfo.windowCount = 0;

    EnumWindows(EnumWindowsProc, (LPARAM)&searchInfo);

    std::cout << "Scan complete. Total windows found: " << searchInfo.windowCount << std::endl;
    
    system("pause"); 
    return 0;
}