#include "FcEngine.h"
#include "Dx/Camera.h"
#include "Dx/Dx12Core.h"
#include "Dx/IRenderBackend.h"
#include "Dx/RenderSettings.h"
#include "Dx/Scene.h"
#include "../FcEditor/EditorUI.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <algorithm>
#include <chrono>
#include <memory>

namespace FcEngine
{
    FEngine::FEngine()
        : _app(std::make_unique<FWin::FWin32App>())
    {
    }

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

        if (!_app->Init(hInstance, pTitle, pWindowClass, nCmdShow))
        {
            return FALSE;
        }

        std::unique_ptr<FDX::IRenderBackend> renderer = std::make_unique<FDX::Dx12Core>();
        uint32_t initialWidth = 1280;
        uint32_t initialHeight = 800;
        _app->GetClientSize(initialWidth, initialHeight);

        if (!renderer->Initialize(_app->GetWnd(), initialWidth, initialHeight))
        {
            MessageBoxW(_app->GetWnd(),
                L"Direct3D 12 initialization failed. Check the debug output for details.",
                pTitle, MB_OK | MB_ICONERROR);
            renderer->Shutdown();
            return E_FAIL;
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::StyleColorsDark();

        if (!ImGui_ImplWin32_Init(_app->GetWnd()) || !renderer->InitImGuiBackend())
        {
            renderer->ShutdownImGuiBackend();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            renderer->Shutdown();
            return E_FAIL;
        }

        _app->SetResizeCallback([&](UINT width, UINT height)
        {
            renderer->Resize(width, height);
        });

        FDX::Scene scene = FDX::CreateDefaultScene();
        FDX::Camera camera;
        FDX::RenderSettings renderSettings;
        const FDX::BackendCapabilities capabilities = renderer->GetCapabilities();
        renderSettings.rayTracingSupported = capabilities.supportsRayTracing;
        renderSettings.SyncMode(false);

        const auto startTime = std::chrono::steady_clock::now();
        auto previousTime = startTime;

        const int result = _app->UpdateLoop([&]()
        {
            uint32_t clientWidth = 0;
            uint32_t clientHeight = 0;
            if (!_app->GetClientSize(clientWidth, clientHeight) || clientWidth == 0 || clientHeight == 0)
            {
                return;
            }

            renderer->Resize(clientWidth, clientHeight);

            const auto now = std::chrono::steady_clock::now();
            const float deltaSeconds = (std::min)(
                std::chrono::duration<float>(now - previousTime).count(), 0.1f);
            const float elapsedSeconds = std::chrono::duration<float>(now - startTime).count();
            previousTime = now;

            renderer->NewFrameImGuiBackend();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            const bool wasPlaying = renderSettings.mode == FDX::EngineMode::Play;
            bool isPlaying = wasPlaying;
            FcEditor::EditorFrameInfo editorFrame;
            editorFrame.backendName = capabilities.backendName.c_str();
            editorFrame.deviceName = capabilities.deviceName.c_str();
            editorFrame.supportsRayTracing = capabilities.supportsRayTracing;
            editorFrame.rayTracingActive = &renderSettings.rayTracingActive;
            editorFrame.isPlaying = &isPlaying;
            const FDX::ViewportImageHandle viewportImage = renderer->GetViewportTextureHandle();
            editorFrame.viewportTextureToken = viewportImage.token;
            editorFrame.viewportWidth = renderer->GetViewportWidth();
            editorFrame.viewportHeight = renderer->GetViewportHeight();
            editorFrame.fps = ImGui::GetIO().Framerate;
            editorFrame.sceneRendererAvailable = true;
            editorFrame.resizeViewport = [&](uint32_t width, uint32_t height)
            {
                renderer->ResizeViewport(width, height);
            };
            const bool allowCameraControl = FcEditor::DrawEditorUI(editorFrame);
            if (isPlaying != wasPlaying)
            {
                renderSettings.mode = isPlaying ? FDX::EngineMode::Play : FDX::EngineMode::Edit;
                renderSettings.SyncMode(true);
            }

            const InputState input = _app->PollInputState(allowCameraControl);
            camera.Update(input, deltaSeconds);

            ImGui::Render();

            try
            {
                renderer->BeginFrame();
                renderer->RenderScene(scene, camera, renderSettings, elapsedSeconds);
                renderer->RenderUI(ImGui::GetDrawData());
                renderer->EndFrame();
            }
            catch (...)
            {
                PostQuitMessage(E_FAIL);
            }
        });

        renderer->ShutdownImGuiBackend();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        renderer->Shutdown();
        return result;
    }
}
