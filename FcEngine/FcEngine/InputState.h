#pragma once

namespace FcEngine
{
    struct InputState
    {
        bool forward = false;
        bool backward = false;
        bool left = false;
        bool right = false;
        bool up = false;
        bool down = false;
        bool rightMouseDown = false;
        float mouseDeltaX = 0.0f;
        float mouseDeltaY = 0.0f;
        bool allowCameraControl = false;
    };
}
