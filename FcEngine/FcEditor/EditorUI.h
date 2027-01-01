#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace FcEditor
{
    struct EditorFrameInfo
    {
        const char* backendName = "Unknown";
        const char* deviceName = "Unknown";
        bool supportsRayTracing = false;
        bool* rayTracingActive = nullptr;
        bool* isPlaying = nullptr;
        void* viewportTexture = nullptr;
        uint32_t viewportWidth = 0;
        uint32_t viewportHeight = 0;
        float fps = 0.0f;
        bool sceneRendererAvailable = false;
        std::function<void(uint32_t, uint32_t)> resizeViewport;
    };

    bool DrawEditorUI(const EditorFrameInfo& frame);
}
