#include "Camera.h"

#include <algorithm>
#include <cmath>

namespace FcEngine::Core
{
    void Camera::Update(const FcEngine::InputState& input, float deltaSeconds)
    {
        if (!input.allowCameraControl) return;
        if (input.rightMouseDown)
        {
            yaw += input.mouseDeltaX * lookSensitivity;
            pitch = (std::max)(-1.5607963f, (std::min)(1.5607963f, pitch - input.mouseDeltaY * lookSensitivity));
        }
        const float f=(input.forward?1.f:0.f)-(input.backward?1.f:0.f);
        const float r=(input.right?1.f:0.f)-(input.left?1.f:0.f);
        const float u=(input.up?1.f:0.f)-(input.down?1.f:0.f);
        float x=std::sin(yaw)*f+std::cos(yaw)*r, y=u, z=std::cos(yaw)*f-std::sin(yaw)*r;
        const float length=std::sqrt(x*x+y*y+z*z);
        if (length>0) { const float scale=moveSpeed*deltaSeconds/length; position.x+=x*scale; position.y+=y*scale; position.z+=z*scale; }
    }

    FMath::Matrix4 Camera::GetViewMatrix() const
    {
        return FMath::LookToLH(position, {std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)}, {0,1,0});
    }

    FMath::Matrix4 Camera::GetProjectionMatrix(float aspectRatio) const
    {
        return FMath::PerspectiveFovLH(fovY, aspectRatio > 0 ? aspectRatio : 1.0f, nearZ, farZ);
    }
}
