#pragma once

#include "../InputState.h"
#include "Math.h"

namespace FcEngine::Core
{
    struct Camera
    {
        FMath::Vector3 position = { 6.5f, 5.2f, -8.5f };
        float yaw = -0.652f;
        float pitch = -0.470f;
        float fovY = 0.7853981633974483f;
        float nearZ = 0.1f;
        float farZ = 100.0f;
        float moveSpeed = 5.0f;
        float lookSensitivity = 0.005f;

        void Update(const FcEngine::InputState& input, float deltaSeconds);
        FMath::Matrix4 GetViewMatrix() const;
        FMath::Matrix4 GetProjectionMatrix(float aspectRatio) const;
    };
}
