#version 330 core
in vec3 vNormal;
in vec3 vFragPos;
in vec2 vUV;
in vec4 vFragPosLightSpace;

out vec4 FragColor;

#define MAX_POINT_LIGHTS 4
const float PI = 3.14159265359;

struct DirLight {
    vec3 direction;   // direction the light travels
    vec3 color;       // radiance
};

struct PointLight {
    vec3 position;
    vec3 color;       // radiance at unit distance
};

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;

uniform vec3 uViewPos;
uniform sampler2D uShadowMap;

// Image-based lighting (Stage 4b)
uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBrdfLUT;
uniform float uMaxReflectionLod;
uniform int uUseIBL;

// Material (metallic-roughness workflow)
uniform vec3 uAlbedo;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform sampler2D uAlbedoTex;
uniform int uUseAlbedoTex;   // 1 -> multiply albedo by texture

// ---- Cook-Torrance terms ----
float distributionGGX(vec3 N, vec3 H, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float d = (NdotH * NdotH) * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}

float geometrySchlickGGX(float NdotV, float roughness)
{
    // Direct lighting remapping of roughness.
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Roughness-aware Fresnel for the ambient/IBL term.
vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
    vec3 r = max(vec3(1.0 - roughness), F0);
    return F0 + (r - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float shadowFactor(vec4 fragPosLightSpace, vec3 N, vec3 L)
{
    vec3 proj = fragPosLightSpace.xyz / fragPosLightSpace.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0) return 0.0;

    float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0008);
    float shadow = 0.0;
    vec2 texel = 1.0 / textureSize(uShadowMap, 0);
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) {
            float pcf = texture(uShadowMap, proj.xy + vec2(x, y) * texel).r;
            shadow += (proj.z - bias > pcf) ? 1.0 : 0.0;
        }
    return shadow / 9.0;
}

// Outgoing radiance contribution from one light.
vec3 brdfContribution(vec3 N, vec3 V, vec3 L, vec3 radiance,
                      vec3 albedo, vec3 F0)
{
    vec3 H = normalize(V + L);
    float NDF = distributionGGX(N, H, uRoughness);
    float G = geometrySmith(N, V, L, uRoughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 numerator = NDF * G * F;
    float denom = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
    vec3 specular = numerator / denom;

    vec3 kS = F;
    vec3 kD = (vec3(1.0) - kS) * (1.0 - uMetallic);

    float NdotL = max(dot(N, L), 0.0);
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

void main()
{
    vec3 albedo = uAlbedo;
    if (uUseAlbedoTex == 1) albedo *= texture(uAlbedoTex, vUV).rgb;

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vFragPos);
    vec3 F0 = mix(vec3(0.04), albedo, uMetallic);

    vec3 Lo = vec3(0.0);

    // Directional light (shadowed)
    {
        vec3 L = normalize(-uDirLight.direction);
        vec3 c = brdfContribution(N, V, L, uDirLight.color, albedo, F0);
        float shadow = shadowFactor(vFragPosLightSpace, N, L);
        Lo += (1.0 - shadow) * c;
    }

    // Point lights with inverse-square falloff
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointLights[i].position - vFragPos;
        float dist = length(toLight);
        vec3 L = toLight / dist;
        vec3 radiance = uPointLights[i].color / (dist * dist);
        Lo += brdfContribution(N, V, L, radiance, albedo, F0);
    }

    // Ambient term: image-based lighting when available, else a flat fallback.
    vec3 ambient;
    if (uUseIBL == 1) {
        vec3 F = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, uRoughness);
        vec3 kS = F;
        vec3 kD = (1.0 - kS) * (1.0 - uMetallic);

        // Diffuse IBL
        vec3 irradiance = texture(uIrradianceMap, N).rgb;
        vec3 diffuse = irradiance * albedo;

        // Specular IBL (split-sum: prefiltered env * BRDF LUT)
        vec3 R = reflect(-V, N);
        vec3 prefiltered =
            textureLod(uPrefilterMap, R, uRoughness * uMaxReflectionLod).rgb;
        vec2 brdf =
            texture(uBrdfLUT, vec2(max(dot(N, V), 0.0), uRoughness)).rg;
        vec3 specular = prefiltered * (F * brdf.x + brdf.y);

        ambient = (kD * diffuse + specular) * uAO;
    } else {
        ambient = vec3(0.03) * albedo * uAO;
    }
    vec3 color = ambient + Lo;

    // HDR tone mapping (ACES approximation) + gamma correction.
    color = (color * (2.51 * color + 0.03)) /
            (color * (2.43 * color + 0.59) + 0.14);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
