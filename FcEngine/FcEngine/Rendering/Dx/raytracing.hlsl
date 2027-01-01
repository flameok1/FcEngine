// Placeholder DXR shader library for Milestone 1 DXC (lib_6_3) build pipeline verification.
// Full RayGen / ClosestHit / Miss shaders will be implemented in Milestone 4.

RWTexture2D<float4> gOutput : register(u0);

[shader("raygeneration")]
void RayGen()
{
    uint2 launchIndex = DispatchRaysIndex().xy;
    gOutput[launchIndex] = float4(0.0f, 0.0f, 0.0f, 1.0f);
}
