#include "Camera.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;

namespace FDX
{
    void Camera::Update(const FcEngine::InputState& input, float deltaSeconds)
    {
        if (!input.allowCameraControl)
        {
            return;
        }

        if (input.rightMouseDown)
        {
            yaw += input.mouseDeltaX * lookSensitivity;
            pitch -= input.mouseDeltaY * lookSensitivity;
            pitch = (std::max)(-XM_PIDIV2 + 0.01f, (std::min)(XM_PIDIV2 - 0.01f, pitch));
        }

        const float forwardInput = (input.forward ? 1.0f : 0.0f) - (input.backward ? 1.0f : 0.0f);
        const float rightInput = (input.right ? 1.0f : 0.0f) - (input.left ? 1.0f : 0.0f);
        const float upInput = (input.up ? 1.0f : 0.0f) - (input.down ? 1.0f : 0.0f);

        XMVECTOR movement = XMVectorSet(
            sinf(yaw) * forwardInput + cosf(yaw) * rightInput,
            upInput,
            cosf(yaw) * forwardInput - sinf(yaw) * rightInput,
            0.0f);

        if (XMVectorGetX(XMVector3LengthSq(movement)) > 0.0f)
        {
            movement = XMVector3Normalize(movement);
            XMVECTOR pos = XMLoadFloat3(&position);
            pos = XMVectorAdd(pos, XMVectorScale(movement, moveSpeed * deltaSeconds));
            XMStoreFloat3(&position, pos);
        }
    }

    XMMATRIX Camera::GetViewMatrix() const
    {
        const XMVECTOR pos = XMLoadFloat3(&position);
        const XMVECTOR forward = XMVectorSet(
            sinf(yaw) * cosf(pitch),
            sinf(pitch),
            cosf(yaw) * cosf(pitch),
            0.0f);
        return XMMatrixLookToLH(pos, forward, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    }

    XMMATRIX Camera::GetProjectionMatrix(float aspectRatio) const
    {
        const float safeAspect = aspectRatio > 0.0f ? aspectRatio : 1.0f;
        return XMMatrixPerspectiveFovLH(fovY, safeAspect, nearZ, farZ);
    }
}
