#pragma once

#include <cstdint>
#include <functional>
#include "../FcEngine/Core/Scene.h"

namespace FcEditor
{
    void ConfigureImGuiLayout();

    struct EditorFrameInfo
    {
        const char* backendName = "Unknown";
        const char* deviceName = "Unknown";
        const char* rayTracingStatus = nullptr;
        bool supportsRayTracing = false;
        bool* rayTracingActive = nullptr;
        bool* isPlaying = nullptr;
        std::uintptr_t viewportTextureToken = 0;
        uint32_t viewportWidth = 0;
        uint32_t viewportHeight = 0;
        float fps = 0.0f;
        bool sceneRendererAvailable = false;
        const FcEngine::Core::Scene* scene = nullptr;
        std::function<void(uint32_t, uint32_t)> resizeViewport;
    };

    bool DrawEditorUI(const EditorFrameInfo& frame);
}
