#include "FWin32App.h"

namespace
{
    constexpr int IDM_ABOUT = 1001;
    constexpr int IDM_EXIT = 1002;
}

namespace FWin
{
    FWin32App::FWin32App()
        :_hInst(nullptr), _hWnd(nullptr)
    {

    }

    bool FWin32App::Init(HINSTANCE hInstance, const WCHAR* pTitle, const WCHAR* pWindowClass, int nCmdShow)
    {
        sTitle = pTitle;
        sWindowClass = pWindowClass;

        WNDCLASSEXW wcex = { 0 };

        wcex.cbSize = sizeof(WNDCLASSEX);

        wcex.style = CS_HREDRAW | CS_VREDRAW;
        wcex.lpfnWndProc = this->WndProc;
        wcex.hInstance = hInstance;
        wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wcex.lpszClassName = sWindowClass.c_str();

        RegisterClassExW(&wcex);

        _hInst = hInstance; // 將執行個體控制代碼儲存在全域變數中

        RECT windowRect = { 0, 0, 1280, 800 };
        AdjustWindowRect(&windowRect, WS_OVERLAPPEDWINDOW, FALSE);
        _hWnd = CreateWindowW(
            sWindowClass.c_str(),
            sTitle.c_str(),
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            windowRect.right - windowRect.left,
            windowRect.bottom - windowRect.top,
            nullptr,
            nullptr,
            hInstance,
            nullptr);

        if (!_hWnd)
        {
            return false;
        }

        ShowWindow(_hWnd, nCmdShow);
        UpdateWindow(_hWnd);

        return true;
    }

    int FWin32App::UpdateLoop(const std::function<void()>& onFrame)
    {
        MSG msg = {};
        while (msg.message != WM_QUIT)
        {
            // 不同於GetMessage會卡到有Message才會回傳，PeekMessage就算沒Message也會回傳
            if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
            else
            {
                onFrame();
            }
        }

        return (int)msg.wParam;
    }

    HWND FWin32App::GetWnd()
    {
        return _hWnd;
    }

    LRESULT CALLBACK FWin32App::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // 剖析功能表選取項目:
            switch (wmId)
            {
            case IDM_ABOUT:
                break;
            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;
            default:
                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            BeginPaint(hWnd, &ps);
            // TODO: 在此新增任何使用 hdc 的繪圖程式碼...

            EndPaint(hWnd, &ps);
        }
        break;
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
        }
        return 0;
    }
}