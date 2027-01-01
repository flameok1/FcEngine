cbuffer SceneConstants : register(b0)
{
    float4x4 g_worldViewProjection;
    float4x4 g_world;
    float4x4 g_normalWorld;
    float4 g_cameraPosition;
    float4 g_baseColorTint;
    float4 g_materialProperties;
};

cbuffer SceneLightConstants : register(b1)
{
    float4 g_keyLightDirectionIntensity;
    float4 g_keyLightColor;
    float4 g_fillLightDirectionIntensity;
    float4 g_fillLightColor;
    float4 g_pointLightPositionIntensity[3];
    float4 g_pointLightColorRadius[3];
};

struct VSInput
{
    float3 position : POSITION;
    float4 color : COLOR;
    float3 normal : NORMAL;
};

struct PSInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 worldPosition : TEXCOORD0;
    float3 normal : TEXCOORD1;
};

PSInput VSMain(VSInput input)
{
    PSInput output;
    output.position = mul(float4(input.position, 1.0f), g_worldViewProjection);
    output.worldPosition = mul(float4(input.position, 1.0f), g_world).xyz;
    output.normal = normalize(mul(float4(input.normal, 0.0f), g_normalWorld).xyz);
    output.color = input.color;
    return output;
}

float3 EvaluatePointLight(
    float3 worldPosition,
    float3 position,
    float3 lightColor,
    float intensity,
    float radius,
    float3 normal,
    float3 viewDirection,
    float3 baseColor,
    float metallic,
    float specularPower)
{
    float3 toLight = position - worldPosition;
    float distanceToLight = length(toLight);
    float3 lightDirection = toLight / max(distanceToLight, 0.001f);
    float falloff = saturate(1.0f - distanceToLight / radius);
    float attenuation = falloff * falloff / (1.0f + 0.12f * distanceToLight * distanceToLight);
    float3 radiance = lightColor * intensity * attenuation;
    float diffuse = max(dot(normal, lightDirection), 0.0f);
    float3 halfVector = normalize(lightDirection + viewDirection);
    float specular = pow(max(dot(normal, halfVector), 0.0f), specularPower);
    float3 f0 = lerp(float3(0.04f, 0.04f, 0.04f), baseColor, metallic);
    return baseColor * (1.0f - metallic) * diffuse * radiance + f0 * specular * radiance;
}

float4 PSMain(PSInput input) : SV_TARGET
{
    float3 normal = normalize(input.normal);
    float3 baseColor = input.color.rgb * g_baseColorTint.rgb;
    if (input.color.r < 0.05f)
    {
        float2 gridCell = abs(frac(input.worldPosition.xz) - 0.5f);
        float gridWidth = max(max(fwidth(input.worldPosition.x), fwidth(input.worldPosition.z)), 0.012f);
        float gridLine = 1.0f - smoothstep(gridWidth, gridWidth * 1.8f, min(gridCell.x, gridCell.y));
        float axisX = 1.0f - smoothstep(0.025f, 0.055f, abs(input.worldPosition.x));
        float axisZ = 1.0f - smoothstep(0.025f, 0.055f, abs(input.worldPosition.z));
        baseColor = input.color.rgb + gridLine * float3(0.055f, 0.09f, 0.13f);
        baseColor = lerp(baseColor, float3(0.12f, 0.34f, 0.48f), max(axisX, axisZ) * 0.8f);
        float fog = saturate(length(input.worldPosition.xz) / 22.0f);
        baseColor = lerp(baseColor, float3(0.025f, 0.04f, 0.07f), fog * 0.75f);
    }

    float roughness = clamp(g_materialProperties.x, 0.04f, 1.0f);
    float metallic = saturate(g_materialProperties.y);
    float specularPower = lerp(128.0f, 8.0f, roughness * roughness);
    float3 viewDirection = normalize(g_cameraPosition.xyz - input.worldPosition);
    float3 keyDirection = normalize(g_keyLightDirectionIntensity.xyz);
    float3 fillDirection = normalize(g_fillLightDirectionIntensity.xyz);
    float keyDiffuse = max(dot(normal, keyDirection), 0.0f);
    float fillDiffuse = max(dot(normal, fillDirection), 0.0f);
    float3 keyHalf = normalize(keyDirection + viewDirection);
    float keySpecular = pow(max(dot(normal, keyHalf), 0.0f), specularPower);
    float3 f0 = lerp(float3(0.04f, 0.04f, 0.04f), baseColor, metallic);

    float3 litColor = baseColor * 0.075f;
    litColor += baseColor * g_keyLightColor.rgb * keyDiffuse * g_keyLightDirectionIntensity.w;
    litColor += baseColor * g_fillLightColor.rgb * fillDiffuse * g_fillLightDirectionIntensity.w;
    litColor += f0 * g_keyLightColor.rgb * keySpecular * g_keyLightDirectionIntensity.w;
    [unroll]
    for (int lightIndex = 0; lightIndex < 3; ++lightIndex)
    {
        litColor += EvaluatePointLight(
            input.worldPosition,
            g_pointLightPositionIntensity[lightIndex].xyz,
            g_pointLightColorRadius[lightIndex].rgb,
            g_pointLightPositionIntensity[lightIndex].w,
            g_pointLightColorRadius[lightIndex].w,
            normal,
            viewDirection,
            baseColor,
            metallic,
            specularPower);
    }
    litColor += baseColor * g_materialProperties.z;

    float3 fresnel = pow(1.0f - saturate(dot(normal, viewDirection)), 5.0f) * float3(0.08f, 0.19f, 0.32f);
    litColor += fresnel * (1.0f - roughness * 0.55f);
    float3 mappedColor = litColor / (1.0f + litColor);
    return float4(pow(saturate(mappedColor), 1.0f / 2.2f), input.color.a);
}
