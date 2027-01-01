struct VertexData
{
    float3 position;
    float4 color;
    float3 normal;
};

struct ItemData
{
    uint vertexOffset;
    uint modelId;
    float2 padding;
    float4 tint;
    float4 material;
};

struct RayPayload { float4 color; uint depth; };
struct ShadowPayload { uint blocked; };

RaytracingAccelerationStructure gScene : register(t0);
StructuredBuffer<VertexData> gVertices : register(t1);
StructuredBuffer<ItemData> gItems : register(t2);
RWTexture2D<float4> gOutput : register(u0);

cbuffer FrameConstants : register(b0)
{
    float4x4 g_inverseViewProjection;
    float4 g_cameraPosition;
    float4 g_keyDirectionIntensity;
    float4 g_keyColor;
    float4 g_fillDirectionIntensity;
    float4 g_fillColor;
    float4 g_pointPositionIntensity[3];
    float4 g_pointColorRadius[3];
    uint2 g_viewportSize;
    float2 g_padding;
};

cbuffer HitConstants : register(b1) { uint g_itemIndex; };

float ShadowVisibility(float3 position, float3 normal, float3 direction, float maxDistance)
{
    RayDesc ray;
    ray.Origin = position + normal * 0.004;
    ray.Direction = direction;
    ray.TMin = 0.001;
    ray.TMax = maxDistance;
    ShadowPayload shadow;
    shadow.blocked = 0;
    TraceRay(gScene, RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH, 0xff, 1, 2, 1, ray, shadow);
    return shadow.blocked == 0 ? 1.0 : 0.0;
}

[shader("raygeneration")]
void RayGen()
{
    uint2 pixel = DispatchRaysIndex().xy;
    float2 uv = (float2(pixel) + 0.5) / float2(DispatchRaysDimensions().xy);
    float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float4 farPoint = mul(float4(ndc, 1.0, 1.0), g_inverseViewProjection);
    farPoint.xyz /= max(farPoint.w, 1e-5);
    RayDesc ray;
    ray.Origin = g_cameraPosition.xyz;
    ray.Direction = normalize(farPoint.xyz - ray.Origin);
    ray.TMin = 0.001;
    ray.TMax = 1000.0;
    RayPayload payload;
    payload.color = float4(0.025, 0.04, 0.07, 1.0);
    payload.depth = 0;
    TraceRay(gScene, RAY_FLAG_NONE, 0xff, 0, 2, 0, ray, payload);
    gOutput[pixel] = payload.color;
}

[shader("miss")]
void Miss(inout RayPayload payload) { payload.color = float4(0.025, 0.04, 0.07, 1.0); }

[shader("miss")]
void ShadowMiss(inout ShadowPayload payload) { payload.blocked = 0; }

[shader("closesthit")]
void ShadowClosestHit(inout ShadowPayload payload, BuiltInTriangleIntersectionAttributes attributes)
{
    payload.blocked = 1;
}

[shader("closesthit")]
void ClosestHit(inout RayPayload payload, BuiltInTriangleIntersectionAttributes attributes)
{
    ItemData item = gItems[g_itemIndex];
    uint firstVertex = item.vertexOffset + PrimitiveIndex() * 3;
    VertexData a = gVertices[firstVertex];
    VertexData b = gVertices[firstVertex + 1];
    VertexData c = gVertices[firstVertex + 2];
    float3 bary = float3(1.0 - attributes.barycentrics.x - attributes.barycentrics.y,
                        attributes.barycentrics.x, attributes.barycentrics.y);
    float3 localNormal = normalize(a.normal * bary.x + b.normal * bary.y + c.normal * bary.z);
    float3 normal = normalize(mul(localNormal, transpose((float3x3)WorldToObject3x4())));
    float3 position = WorldRayOrigin() + RayTCurrent() * WorldRayDirection();
    float3 base = (a.color.rgb * bary.x + b.color.rgb * bary.y + c.color.rgb * bary.z) * item.tint.rgb;
    if (item.modelId == 3)
    {
        float2 cell = abs(frac(position.xz) - 0.5);
        float grid = 1.0 - smoothstep(0.035, 0.07, min(cell.x, cell.y));
        float axisX = 1.0 - smoothstep(0.025, 0.055, abs(position.x));
        float axisZ = 1.0 - smoothstep(0.025, 0.055, abs(position.z));
        base += grid * float3(0.055, 0.09, 0.13);
        base = lerp(base, float3(0.12, 0.34, 0.48), max(axisX, axisZ) * 0.8);
        base = lerp(base, float3(0.025, 0.04, 0.07), saturate(length(position.xz) / 22.0) * 0.75);
    }
    float roughness = clamp(item.material.x, 0.04, 1.0);
    float metallic = saturate(item.material.y);
    float3 viewDirection = normalize(g_cameraPosition.xyz - position);
    float3 f0 = lerp(float3(0.04, 0.04, 0.04), base, metallic);
    float3 color = base * 0.075;
    float3 keyDirection = normalize(g_keyDirectionIntensity.xyz);
    float3 fillDirection = normalize(g_fillDirectionIntensity.xyz);
    float keyVisibility = payload.depth == 0 ? ShadowVisibility(position, normal, keyDirection, 1000.0) : 1.0;
    float fillVisibility = payload.depth == 0 ? ShadowVisibility(position, normal, fillDirection, 1000.0) : 1.0;
    color += base * g_keyColor.rgb * max(dot(normal, keyDirection), 0.0) * g_keyDirectionIntensity.w * keyVisibility;
    color += base * g_fillColor.rgb * max(dot(normal, fillDirection), 0.0) * g_fillDirectionIntensity.w * fillVisibility;
    float3 keyHalf = normalize(keyDirection + viewDirection);
    color += f0 * g_keyColor.rgb * pow(max(dot(normal, keyHalf), 0.0), lerp(128.0, 8.0, roughness * roughness)) * g_keyDirectionIntensity.w * keyVisibility;
    [unroll]
    for (uint i = 0; i < 3; ++i)
    {
        float3 delta = g_pointPositionIntensity[i].xyz - position;
        float distanceToLight = length(delta);
        float3 direction = delta / max(distanceToLight, 0.001);
        float falloff = saturate(1.0 - distanceToLight / max(g_pointColorRadius[i].w, 0.001));
        float attenuation = falloff * falloff / (1.0 + 0.12 * distanceToLight * distanceToLight);
        float visibility = payload.depth == 0 ? ShadowVisibility(position, normal, direction, max(distanceToLight - 0.006, 0.001)) : 1.0;
        float3 halfVector = normalize(direction + viewDirection);
        float specular = pow(max(dot(normal, halfVector), 0.0), lerp(128.0, 8.0, roughness * roughness));
        color += (base * (1.0 - metallic) * max(dot(normal, direction), 0.0) + f0 * specular)
               * g_pointColorRadius[i].rgb * g_pointPositionIntensity[i].w * attenuation * visibility;
    }
    color += base * item.material.z;
    if (payload.depth == 0 && metallic > 0.15)
    {
        RayDesc reflectionRay;
        reflectionRay.Origin = position + normal * 0.004;
        reflectionRay.Direction = reflect(-viewDirection, normal);
        reflectionRay.TMin = 0.001;
        reflectionRay.TMax = 1000.0;
        RayPayload reflection;
        reflection.color = float4(0.025, 0.04, 0.07, 1.0);
        reflection.depth = 1;
        TraceRay(gScene, RAY_FLAG_NONE, 0xff, 0, 2, 0, reflectionRay, reflection);
        color = lerp(color, reflection.color.rgb, saturate(metallic * (1.0 - roughness * 0.65)));
    }
    float3 mapped = color / (1.0 + color);
    payload.color = float4(pow(saturate(mapped), 1.0 / 2.2), 1.0);
}
