#include "FcEngine.h"
#include "Dx/Camera.h"
#include "Dx/Dx12Core.h"
#include "Dx/IRenderBackend.h"
#include "Dx/RenderSettings.h"
#include "Dx/Scene.h"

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

            ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_None);

            bool allowCameraControl = false;
            ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(920.0f, 750.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(240.0f, 180.0f), ImVec2(FLT_MAX, FLT_MAX));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::Begin("Scene View");
            {
                const ImVec2 avail = ImGui::GetContentRegionAvail();
                if (avail.x >= 1.0f && avail.y >= 1.0f)
                {
                    renderer->ResizeViewport(
                        static_cast<uint32_t>(avail.x),
                        static_cast<uint32_t>(avail.y));
                    if (void* viewportHandle = renderer->GetViewportTextureHandle())
                    {
                        ImGui::Image(reinterpret_cast<ImTextureID>(viewportHandle), avail);
                    }
                }
                allowCameraControl = ImGui::IsWindowHovered() && (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsWindowFocused());
            }
            ImGui::End();
            ImGui::PopStyleVar();

            ImGui::SetNextWindowPos(ImVec2(952.0f, 16.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(310.0f, 240.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("FcEngine Status");
            {
                ImGui::Text("Backend: %s", capabilities.backendName.c_str());
                ImGui::Text("Device: %s", capabilities.deviceName.c_str());
                ImGui::Text("DXR Supported: %s", capabilities.supportsRayTracing ? "Yes" : "No");
                ImGui::Separator();

                const bool isPlaying = (renderSettings.mode == FDX::EngineMode::Play);
                if (ImGui::Button(isPlaying ? "Stop" : "Play"))
                {
                    renderSettings.mode = isPlaying ? FDX::EngineMode::Edit : FDX::EngineMode::Play;
                    renderSettings.SyncMode(true);
                }
                ImGui::SameLine();
                ImGui::Text("Mode: %s", isPlaying ? "Play" : "Edit");

                ImGui::BeginDisabled(!renderSettings.rayTracingSupported || renderSettings.mode == FDX::EngineMode::Edit);
                ImGui::Checkbox("Ray Tracing", &renderSettings.rayTracingActive);
                ImGui::EndDisabled();

                ImGui::Text("Viewport: %ux%u", renderer->GetViewportWidth(), renderer->GetViewportHeight());
                ImGui::Text("FPS: %.1f (%.2f ms)",
                    ImGui::GetIO().Framerate,
                    1000.0f / (std::max)(ImGui::GetIO().Framerate, 1.0f));
            }
            ImGui::End();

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
