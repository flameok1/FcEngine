#pragma once

#include "FWin/FWin32App.h"
#include <memory>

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
        std::unique_ptr<FWin::FWin32App> _app;
    };
}
