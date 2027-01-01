#pragma once

#include "../Core/Camera.h"
#include "RenderSettings.h"
#include "../Core/Scene.h"
#include <cstdint>

struct ImDrawData;

namespace FcEngine::Rendering
{
    // Backend-owned viewport image reference. The token is interpreted only by
    // the UI renderer adapter; generation changes whenever the image is rebuilt.
    struct ViewportImageHandle
    {
        std::uintptr_t token = 0;
        uint64_t generation = 0;

        explicit operator bool() const { return token != 0; }
    };

    class IRenderer
    {
    public:
        virtual ~IRenderer() = default;

        virtual bool Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height) = 0;
        virtual void Shutdown() = 0;

        virtual void Resize(uint32_t width, uint32_t height) = 0;
        virtual void ResizeViewport(uint32_t width, uint32_t height) = 0;

        virtual void BeginFrame() = 0;
        virtual void RenderScene(
            const Core::Scene& scene,
            const Core::Camera& camera,
            const RenderSettings& settings,
            float elapsedSeconds) = 0;
        virtual void RenderUI(ImDrawData* drawData) = 0;
        virtual void EndFrame() = 0;

        virtual ViewportImageHandle GetViewportTextureHandle() const = 0;
        virtual uint32_t GetViewportWidth() const = 0;
        virtual uint32_t GetViewportHeight() const = 0;
        virtual BackendCapabilities GetCapabilities() const = 0;

        virtual bool InitImGuiBackend() = 0;
        virtual void ShutdownImGuiBackend() = 0;
        virtual void NewFrameImGuiBackend() = 0;
    };
}
