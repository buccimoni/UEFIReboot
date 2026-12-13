#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cwchar>
#include <objidl.h>
#include <gdiplus.h>
#include <cstring>
#include "resource.h"

using namespace Gdiplus;

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")

namespace
{
    constexpr int ID_REBOOT_BUTTON = 1001;
    const COLORREF APP_COLOR_BACKGROUND = RGB(242, 246, 252);
    const COLORREF APP_COLOR_CARD = RGB(255, 255, 255);
    const COLORREF APP_COLOR_TEXT = RGB(28, 43, 67);
    const COLORREF APP_COLOR_MUTED = RGB(100, 116, 139);
    const COLORREF APP_COLOR_BLUE = RGB(22, 119, 232);
    const COLORREF APP_COLOR_BLUE_HOVER = RGB(0, 78, 170);

    HICON g_appIcon = nullptr;
    ULONG_PTR g_gdiplusToken = 0;
    Bitmap* g_appLogo = nullptr;
    HWND g_rebootButton = nullptr;
    bool g_rebootButtonHot = false;
    HFONT g_titleFont = nullptr;
    HFONT g_smallFont = nullptr;
    HFONT g_buttonFont = nullptr;

    void DrawTextLine(HDC dc, const wchar_t* text, RECT rect, HFONT font,
        COLORREF color, UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE)
    {
        const auto oldFont = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color);
        DrawTextW(dc, text, -1, &rect, format);
        SelectObject(dc, oldFont);
    }

    void FillRoundRect(HDC dc, const RECT& rect, int radius, COLORREF color,
        COLORREF border = RGB(255, 255, 255))
    {
        HBRUSH brush = CreateSolidBrush(color);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ oldBrush = SelectObject(dc, brush);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
    }

    void StartUefiReboot(HWND owner)
    {
        const int answer = MessageBoxW(
            owner,
            L"Windows を再起動して UEFI 設定画面を開きます。\n"
            L"作業中のデータを保存しましたか？",
            L"UEFI への再起動確認",
            MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2);

        if (answer != IDOK)
            return;

        wchar_t systemDirectory[MAX_PATH]{};
        constexpr UINT capacity = static_cast<UINT>(sizeof(systemDirectory) / sizeof(systemDirectory[0]));
        const UINT length = GetSystemDirectoryW(systemDirectory, capacity);

        if (length == 0 || length >= capacity)
        {
            MessageBoxW(owner,
                L"Windows のシステムフォルダーを取得できませんでした。",
                L"エラー", MB_OK | MB_ICONERROR);
            return;
        }

        std::wstring shutdownPath(systemDirectory);
        shutdownPath += L"\\shutdown.exe";

        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = SEE_MASK_NOCLOSEPROCESS;
        info.hwnd = owner;
        info.lpVerb = L"runas";
        info.lpFile = shutdownPath.c_str();
        info.lpParameters = L"/r /fw /t 0";
        info.nShow = SW_HIDE;

        if (!ShellExecuteExW(&info))
        {
            const DWORD error = GetLastError();
            if (error == ERROR_CANCELLED)
                return;

            wchar_t message[256]{};
            swprintf_s(message,
                L"UEFI への再起動を開始できませんでした。\nエラーコード: %lu",
                error);
            MessageBoxW(owner, message, L"エラー", MB_OK | MB_ICONERROR);
            return;
        }

        if (info.hProcess)
            CloseHandle(info.hProcess);
    }

    void PaintWindow(HWND window, HDC dc)
    {
        RECT client{};
        GetClientRect(window, &client);

        HBRUSH background = CreateSolidBrush(APP_COLOR_BACKGROUND);
        FillRect(dc, &client, background);
        DeleteObject(background);

        RECT card{ 16, 14, client.right - 16, client.bottom - 14 };
        FillRoundRect(dc, card, 18, APP_COLOR_CARD, RGB(225, 233, 244));

        // Draw the embedded PNG directly with GDI+ for clean downscaling.
        if (g_appLogo)
        {
            Graphics graphics(dc);
            graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            graphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            graphics.DrawImage(g_appLogo, 34, 31, 44, 44);
        }

        RECT title{ 91, 30, 300, 57 };
        DrawTextLine(dc, L"UEFI Reboot", title, g_titleFont, APP_COLOR_TEXT);
        RECT subtitle{ 92, 56, client.right - 32, 80 };
        DrawTextLine(dc, L"Windows から UEFI 設定画面へ", subtitle, g_smallFont, APP_COLOR_MUTED);

        RECT note{ 37, 169, client.right - 34, 192 };
        DrawTextLine(dc, L"実行前に、作業中のファイルを保存してください。",
            note, g_smallFont, APP_COLOR_MUTED);
    }

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CREATE:
        {
            g_titleFont = CreateFontW(22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
            g_smallFont = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Yu Gothic UI");
            g_buttonFont = CreateFontW(17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Yu Gothic UI");

            g_rebootButton = CreateWindowExW(
                0, L"BUTTON", L"⟳   再起動して UEFI に入る",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_NOTIFY,
                34, 103, 436, 52,
                window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REBOOT_BUTTON)),
                GetModuleHandleW(nullptr), nullptr);
            if (!g_rebootButton)
                return -1;
            SendMessageW(g_rebootButton, WM_SETFONT, reinterpret_cast<WPARAM>(g_buttonFont), TRUE);
            return 0;
        }

        case WM_DRAWITEM:
        {
            const auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
            if (item->CtlID == ID_REBOOT_BUTTON)
            {
                const bool pressed = (item->itemState & ODS_SELECTED) != 0;
                const bool hot = g_rebootButtonHot || (item->itemState & ODS_HOTLIGHT) != 0;
                const COLORREF fill = pressed ? RGB(0, 52, 125) :
                    (hot ? APP_COLOR_BLUE_HOVER : APP_COLOR_BLUE);
                FillRoundRect(item->hDC, item->rcItem, 12, fill, fill);

                RECT text = item->rcItem;
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC, RGB(255, 255, 255));
                HGDIOBJ oldFont = SelectObject(item->hDC, g_buttonFont);
                DrawTextW(item->hDC, L"⟳   再起動して UEFI に入る", -1, &text,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(item->hDC, oldFont);

                if (item->itemState & ODS_FOCUS)
                {
                    InflateRect(&text, -7, -7);
                    DrawFocusRect(item->hDC, &text);
                }
                return TRUE;
            }
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(window, &ps);
            PaintWindow(window, dc);
            EndPaint(window, &ps);
            return 0;
        }

        case WM_COMMAND:
            if (LOWORD(wParam) == ID_REBOOT_BUTTON && HIWORD(wParam) == BN_HILITE)
            {
                g_rebootButtonHot = true;
                InvalidateRect(g_rebootButton, nullptr, FALSE);
                return 0;
            }
            if (LOWORD(wParam) == ID_REBOOT_BUTTON && HIWORD(wParam) == BN_UNHILITE)
            {
                g_rebootButtonHot = false;
                InvalidateRect(g_rebootButton, nullptr, FALSE);
                return 0;
            }
            if (LOWORD(wParam) == ID_REBOOT_BUTTON && HIWORD(wParam) == BN_CLICKED)
            {
                StartUefiReboot(window);
                return 0;
            }
            break;

        case WM_DESTROY:
            if (g_titleFont) DeleteObject(g_titleFont);
            if (g_smallFont) DeleteObject(g_smallFont);
            if (g_buttonFont) DeleteObject(g_buttonFont);
            PostQuitMessage(0);
            return 0;
        }

        return DefWindowProcW(window, message, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    GdiplusStartupInput gdiplusStartupInput;
    if (GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, nullptr) != Ok)
    {
        MessageBoxW(nullptr, L"GDI+ を初期化できませんでした。",
            L"UEFI Reboot", MB_OK | MB_ICONERROR);
        return 1;
    }

    // Load the PNG bytes from the executable's RCDATA resource.
    HRSRC logoResource = FindResourceW(instance, MAKEINTRESOURCEW(IDR_APP_LOGO), RT_RCDATA);
    if (logoResource)
    {
        HGLOBAL loadedResource = LoadResource(instance, logoResource);
        const DWORD logoSize = SizeofResource(instance, logoResource);
        const void* logoData = loadedResource ? LockResource(loadedResource) : nullptr;
        if (logoData && logoSize > 0)
        {
            HGLOBAL imageBuffer = GlobalAlloc(GMEM_MOVEABLE, logoSize);
            if (imageBuffer)
            {
                void* buffer = GlobalLock(imageBuffer);
                if (buffer)
                {
                    std::memcpy(buffer, logoData, logoSize);
                    GlobalUnlock(imageBuffer);
                    IStream* imageStream = nullptr;
                    if (SUCCEEDED(CreateStreamOnHGlobal(imageBuffer, TRUE, &imageStream)))
                    {
                        g_appLogo = new Bitmap(imageStream);
                        imageStream->Release();
                        imageBuffer = nullptr; // The stream owns the HGLOBAL.
                    }
                }
                if (imageBuffer)
                    GlobalFree(imageBuffer);
            }
        }
    }

    const wchar_t CLASS_NAME[] = L"UEFIRebootWindowClass";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hIcon = static_cast<HICON>(LoadImageW(instance,
        MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance,
        MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    g_appIcon = static_cast<HICON>(LoadImageW(instance,
        MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = CLASS_NAME;

    if (!RegisterClassExW(&wc))
    {
        MessageBoxW(nullptr, L"ウィンドウクラスを登録できませんでした。",
            L"UEFI Reboot", MB_OK | MB_ICONERROR);
        return 1;
    }

    RECT windowRect{ 0, 0, 504, 210 };
    AdjustWindowRect(&windowRect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    HWND window = CreateWindowExW(
        0, CLASS_NAME, L"UEFI Reboot",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        windowRect.right - windowRect.left, windowRect.bottom - windowRect.top,
        nullptr, nullptr, instance, nullptr);

    if (!window)
    {
        MessageBoxW(nullptr, L"ウィンドウを作成できませんでした。",
            L"UEFI Reboot", MB_OK | MB_ICONERROR);
        delete g_appLogo;
        GdiplusShutdown(g_gdiplusToken);
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_appIcon) DestroyIcon(g_appIcon);
    if (wc.hIcon) DestroyIcon(wc.hIcon);
    if (wc.hIconSm) DestroyIcon(wc.hIconSm);
    delete g_appLogo;
    if (g_gdiplusToken)
        GdiplusShutdown(g_gdiplusToken);
    return static_cast<int>(msg.wParam);
}
