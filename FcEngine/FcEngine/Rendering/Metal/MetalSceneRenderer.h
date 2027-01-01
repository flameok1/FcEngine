#pragma once

#import <Metal/Metal.h>
#include "../../Core/Camera.h"
#include "../../Core/Scene.h"

class MetalSceneRenderer
{
public:
    bool Initialize(id<MTLDevice> device);
    void Resize(uint32_t width, uint32_t height);
    void Render(const FcEngine::Core::Scene& scene, const FcEngine::Core::Camera& camera, float elapsedSeconds, bool playMode);
    id<MTLTexture> ViewportTexture() const { return m_color; }
    uint32_t Width() const { return m_width; }
    uint32_t Height() const { return m_height; }

private:
    id<MTLDevice> m_device = nil;
    id<MTLCommandQueue> m_queue = nil;
    id<MTLRenderPipelineState> m_pipeline = nil;
    id<MTLDepthStencilState> m_depthState = nil;
    id<MTLTexture> m_color = nil;
    id<MTLTexture> m_depth = nil;
    id<MTLBuffer> m_meshes[5] = {};
    NSUInteger m_vertexCounts[5] = {};
    uint32_t m_width = 1;
    uint32_t m_height = 1;
};
