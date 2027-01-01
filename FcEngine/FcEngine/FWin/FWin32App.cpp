#include "FWin32App.h"
#include <imgui.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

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
            this);

        if (!_hWnd)
        {
            return false;
        }

        SetWindowLongPtrW(_hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

        ShowWindow(_hWnd, nCmdShow);
        UpdateWindow(_hWnd);

        return true;
    }

    void FWin32App::SetResizeCallback(std::function<void(UINT, UINT)> onResize)
    {
        _onResize = std::move(onResize);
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

    bool FWin32App::GetClientSize(uint32_t& width, uint32_t& height) const
    {
        RECT clientRect = {};
        if (!_hWnd || !GetClientRect(_hWnd, &clientRect))
        {
            return false;
        }
        width = static_cast<uint32_t>(clientRect.right - clientRect.left);
        height = static_cast<uint32_t>(clientRect.bottom - clientRect.top);
        return true;
    }

    FcEngine::InputState FWin32App::PollInputState(bool allowCameraControl)
    {
        FcEngine::InputState input;
        input.allowCameraControl = allowCameraControl && (GetForegroundWindow() == _hWnd);
        if (!input.allowCameraControl)
        {
            _hasMousePosition = false;
            return input;
        }

        input.rightMouseDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
        if (input.rightMouseDown)
        {
            POINT mousePosition = {};
            if (GetCursorPos(&mousePosition) && ScreenToClient(_hWnd, &mousePosition))
            {
                if (_hasMousePosition)
                {
                    input.mouseDeltaX = static_cast<float>(mousePosition.x - _previousMousePosition.x);
                    input.mouseDeltaY = static_cast<float>(mousePosition.y - _previousMousePosition.y);
                }
                _previousMousePosition = mousePosition;
                _hasMousePosition = true;
            }
        }
        else
        {
            _hasMousePosition = false;
        }

        input.forward = (GetAsyncKeyState('W') & 0x8000) != 0;
        input.backward = (GetAsyncKeyState('S') & 0x8000) != 0;
        input.left = (GetAsyncKeyState('A') & 0x8000) != 0;
        input.right = (GetAsyncKeyState('D') & 0x8000) != 0;
        input.up = (GetAsyncKeyState('E') & 0x8000) != 0;
        input.down = (GetAsyncKeyState('Q') & 0x8000) != 0;
        return input;
    }

    LRESULT CALLBACK FWin32App::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam))
        {
            return true;
        }

        switch (message)
        {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED)
            {
                auto* app = reinterpret_cast<FWin32App*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
                if (app && app->_onResize)
                {
                    app->_onResize(static_cast<UINT>(LOWORD(lParam)), static_cast<UINT>(HIWORD(lParam)));
                }
            }
            return 0;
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