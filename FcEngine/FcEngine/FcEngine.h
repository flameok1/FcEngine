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
    class FEngine
    {
    public:
        FCENGINE_API FEngine();
        FCENGINE_API ~FEngine();

        FCENGINE_API int Run(
            HINSTANCE hInstance,
            const WCHAR* pTitle,
            const WCHAR* pWindowClass,
            int nCmdShow);

    private:
        std::unique_ptr<FWin::FWin32App> _app;
    };
}
