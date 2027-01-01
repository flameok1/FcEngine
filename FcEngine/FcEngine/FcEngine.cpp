#include "FcEngine.h"
#include "Dx/Dx12Core.h"

#include <memory>

namespace FcEngine
{
    FEngine::FEngine() = default;

    FEngine::~FEngine() = default;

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

        _app.SetResizeCallback([&](UINT width, UINT height)
        {
            renderer->OnResize(width, height);
        });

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
