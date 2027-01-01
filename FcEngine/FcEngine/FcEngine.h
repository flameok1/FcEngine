#pragma once

#include "FWin/FWin32App.h"

#if defined(FCENGINE_EXPORTS)
#define FCENGINE_API __declspec(dllexport)
#else
#define FCENGINE_API __declspec(dllimport)
#endif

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
        FCENGINE_API FEngine();
        FCENGINE_API ~FEngine();

        FCENGINE_API int Run(
            HINSTANCE hInstance,
            const WCHAR* pTitle,
            const WCHAR* pWindowClass,
            int nCmdShow,
            RenderBackend backend);

    private:
        FWin::FWin32App _app;
    };
}
