#pragma once
#include "../targetver.h"
#include "../InputState.h"
#define WIN32_LEAN_AND_MEAN             // 從 Windows 標頭排除不常使用的項目
// Windows 標頭檔
#include <windows.h>
// C 執行階段標頭檔
#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#include <tchar.h>
#include <cstdint>
#include <string>
#include <functional>


namespace FWin
{

	class FWin32App
	{
    public:
        FWin32App();

    private:

		HINSTANCE _hInst;                                // 目前執行個體
        HWND _hWnd;

        std::wstring sTitle;
        std::wstring sWindowClass;
        std::function<void(UINT, UINT)> _onResize;
        POINT _previousMousePosition = {};
        bool _hasMousePosition = false;


    public:
        bool Init(HINSTANCE hInstance, const WCHAR* pTitle, const WCHAR* pWindowClass, int nCmdShow);

        void SetResizeCallback(std::function<void(UINT, UINT)> onResize);

        int UpdateLoop(const std::function<void()>& onFrame);

        bool GetClientSize(uint32_t& width, uint32_t& height) const;
        FcEngine::InputState PollInputState(bool allowCameraControl);

        HWND GetWnd();

    private:
        static LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
	};
}
