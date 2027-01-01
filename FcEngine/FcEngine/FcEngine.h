#pragma once

#include "FWin/FWin32App.h"

namespace FcEngine
{
    enum class RenderBackend
    {
        DirectX12,
        OpenGL
    };

    class FEngine
    {
    public:
        int Run(
            HINSTANCE hInstance,
            const WCHAR* pTitle,
            const WCHAR* pWindowClass,
            int nCmdShow,
            RenderBackend backend);

    private:
        FWin::FWin32App _app;
    };
}
