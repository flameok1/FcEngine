#pragma once

#include "Camera.h"
#include "RenderSettings.h"
#include "Scene.h"
#include <cstdint>

struct ImDrawData;

namespace FDX
{
    class IRenderBackend
    {
    public:
        virtual ~IRenderBackend() = default;

        virtual bool Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height) = 0;
        virtual void Shutdown() = 0;

        virtual void Resize(uint32_t width, uint32_t height) = 0;
        virtual void ResizeViewport(uint32_t width, uint32_t height) = 0;

        virtual void BeginFrame() = 0;
        virtual void RenderScene(
            const Scene& scene,
            const Camera& camera,
            const RenderSettings& settings,
            float elapsedSeconds) = 0;
        virtual void RenderUI(ImDrawData* drawData) = 0;
        virtual void EndFrame() = 0;

        virtual void* GetViewportTextureHandle() const = 0;
        virtual uint32_t GetViewportWidth() const = 0;
        virtual uint32_t GetViewportHeight() const = 0;
        virtual BackendCapabilities GetCapabilities() const = 0;

        virtual bool InitImGuiBackend() = 0;
        virtual void ShutdownImGuiBackend() = 0;
        virtual void NewFrameImGuiBackend() = 0;
    };
}
