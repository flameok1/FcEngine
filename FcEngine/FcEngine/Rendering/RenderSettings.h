#pragma once

#include <string>

namespace FcEngine::Rendering
{
    enum class EngineMode
    {
        Edit,
        Play
    };

    struct RenderSettings
    {
        EngineMode mode = EngineMode::Edit;
        bool enableRayTracingInPlay = true;
        bool rayTracingActive = false;
        bool rayTracingSupported = false;

        void SyncMode(bool resetActiveOnEnterPlay = false)
        {
            if (mode == EngineMode::Edit)
            {
                rayTracingActive = false;
            }
            else if (resetActiveOnEnterPlay)
            {
                rayTracingActive = rayTracingSupported && enableRayTracingInPlay;
            }
            else if (!rayTracingSupported)
            {
                rayTracingActive = false;
            }
        }
    };

    struct BackendCapabilities
    {
        bool supportsRayTracing = false;
        std::string backendName;
        std::string deviceName;
        std::string rayTracingStatus;
    };
}
