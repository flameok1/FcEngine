#pragma once

#include "InputState.h"
#include <DirectXMath.h>

namespace FDX
{
    struct Camera
    {
        DirectX::XMFLOAT3 position = { 6.5f, 5.2f, -8.5f };
        float yaw = -0.652f;
        float pitch = -0.470f;
        float fovY = DirectX::XM_PIDIV4;
        float nearZ = 0.1f;
        float farZ = 100.0f;
        float moveSpeed = 5.0f;
        float lookSensitivity = 0.005f;

        void Update(const FcEngine::InputState& input, float deltaSeconds);
        DirectX::XMMATRIX GetViewMatrix() const;
        DirectX::XMMATRIX GetProjectionMatrix(float aspectRatio) const;
    };
}
