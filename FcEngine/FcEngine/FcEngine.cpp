#include "FcEngine.h"
#include "Dx/Dx12Core.h"

#include <memory>

namespace FcEngine
{
    int FEngine::Run(
        HINSTANCE hInstance,
        const WCHAR* pTitle,
        const WCHAR* pWindowClass,
        int nCmdShow,
        RenderBackend backend)
    {
        if (backend != RenderBackend::DirectX12)
        {
            MessageBoxW(nullptr, L"The selected rendering backend is not implemented.",
                pTitle, MB_OK | MB_ICONERROR);
            return static_cast<int>(E_NOTIMPL);
        }

        if (!_app.Init(hInstance, pTitle, pWindowClass, nCmdShow))
        {
            return FALSE;
        }

        auto renderer = std::make_unique<FDX::Dx12Core>(
            1280, 800, L"DX12 Render Scene", _app.GetWnd());
        const HRESULT initResult = renderer->OnInit();
        if (FAILED(initResult))
        {
            MessageBoxW(_app.GetWnd(),
                L"Direct3D 12 initialization failed. Check the debug output for details.",
                pTitle, MB_OK | MB_ICONERROR);
            renderer->OnDestroy();
            return static_cast<int>(initResult);
        }

        const int result = _app.UpdateLoop([&]()
        {
            const HRESULT updateResult = renderer->OnRender();
            if (FAILED(updateResult))
            {
                PostQuitMessage(static_cast<int>(updateResult));
            }
        });

        renderer->OnDestroy();
        return result;
    }
}

int WINAPI wWinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    PWSTR,
    int nCmdShow)
{
    FcEngine::FEngine engine;
    return engine.Run(
        hInstance,
        L"FcEngine",
        L"FcEngineWindowClass",
        nCmdShow,
        FcEngine::RenderBackend::DirectX12);
}
