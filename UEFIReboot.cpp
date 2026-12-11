#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cwchar>
#include "resource.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

namespace
{
    constexpr int ID_REBOOT_BUTTON = 1001;

    void StartUefiReboot(HWND owner)
    {
        const int answer = MessageBoxW(
            owner,
            L"Windows を再起動して UEFI を開きます。\n"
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
                return; // The user cancelled the UAC prompt.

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

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CREATE:
            CreateWindowExW(
                0, L"STATIC",
                L"Windows を再起動し、UEFI 設定画面を開きます。",
                WS_CHILD | WS_VISIBLE | SS_CENTER,
                18, 18, 344, 42,
                window, nullptr, GetModuleHandleW(nullptr), nullptr);

            if (!CreateWindowExW(
                0, L"BUTTON", L"再起動して UEFI に入る",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                78, 72, 224, 42,
                window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REBOOT_BUTTON)),
                GetModuleHandleW(nullptr), nullptr))
                return -1;
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == ID_REBOOT_BUTTON && HIWORD(wParam) == BN_CLICKED)
            {
                StartUefiReboot(window);
                return 0;
            }
            break;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }

        return DefWindowProcW(window, message, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    const wchar_t CLASS_NAME[] = L"UEFIRebootWindowClass";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = CLASS_NAME;

    if (!RegisterClassExW(&wc))
    {
        MessageBoxW(nullptr, L"ウィンドウクラスを登録できませんでした。",
            L"UEFI Reboot", MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND window = CreateWindowExW(
        0, CLASS_NAME, L"UEFI Reboot",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 165,
        nullptr, nullptr, instance, nullptr);

    if (!window)
    {
        MessageBoxW(nullptr, L"ウィンドウを作成できませんでした。",
            L"UEFI Reboot", MB_OK | MB_ICONERROR);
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

    return static_cast<int>(msg.wParam);
}
