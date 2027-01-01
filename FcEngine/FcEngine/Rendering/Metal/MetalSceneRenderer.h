#pragma once

#import <Metal/Metal.h>
#include "../../Core/Camera.h"
#include "../../Core/Scene.h"
#include "../IRenderer.h"
#import <QuartzCore/CAMetalLayer.h>
#include <vector>

class MetalSceneRenderer final : public FcEngine::Rendering::IRenderer
{
public:
    bool Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height) override;
    void Shutdown() override;
    void Resize(uint32_t width, uint32_t height) override;
    void ResizeViewport(uint32_t width, uint32_t height) override;
    void BeginFrame() override;
    void RenderScene(const FcEngine::Core::Scene& scene, const FcEngine::Core::Camera& camera,
        const FcEngine::Rendering::RenderSettings& settings, float elapsedSeconds) override;
    void RenderUI(ImDrawData* drawData) override;
    void EndFrame() override;
    FcEngine::Rendering::ViewportImageHandle GetViewportTextureHandle() const override;
    uint32_t GetViewportWidth() const override { return m_width; }
    uint32_t GetViewportHeight() const override { return m_height; }
    FcEngine::Rendering::BackendCapabilities GetCapabilities() const override { return m_capabilities; }
    bool InitImGuiBackend() override;
    void ShutdownImGuiBackend() override;
    void NewFrameImGuiBackend() override;
    id<MTLTexture> ViewportTexture() const { return m_color; }

private:
    bool InitializeDevice(id<MTLDevice> device);
    id<MTLDevice> m_device = nil;
    id<MTLCommandQueue> m_queue = nil;
    id<MTLRenderPipelineState> m_pipeline = nil;
    id<MTLDepthStencilState> m_depthState = nil;
    id<MTLTexture> m_color = nil;
    id<MTLTexture> m_depth = nil;
    CAMetalLayer* m_layer = nil;
    id<CAMetalDrawable> m_drawable = nil;
    MTLRenderPassDescriptor* m_presentPass = nil;
    id<MTLCommandBuffer> m_presentCommandBuffer = nil;
    id<MTLRenderCommandEncoder> m_presentEncoder = nil;
    std::vector<id<MTLBuffer>> m_meshes;
    std::vector<NSUInteger> m_vertexCounts;
    uint32_t m_width = 1;
    uint32_t m_height = 1;
    uint32_t m_windowWidth = 1;
    uint32_t m_windowHeight = 1;
    uint64_t m_viewportGeneration = 0;
    bool m_imguiBackendInitialized = false;
    FcEngine::Rendering::BackendCapabilities m_capabilities;
};
