#version 330 core
// Deferred lighting pass: reconstruct surface attributes from the G-buffer and
// run the same Cook-Torrance PBR + IBL + shadow lighting as the forward shader,
// once per screen pixel instead of once per fragment drawn.
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedo;
uniform sampler2D gMaterial;   // r=metallic, g=roughness, b=ao

uniform sampler2D uShadowMap;
uniform mat4 uLightSpaceMatrix;

uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBrdfLUT;
uniform float uMaxReflectionLod;

uniform vec3 uViewPos;

#define MAX_POINT_LIGHTS 4
const float PI = 3.14159265359;

struct DirLight { vec3 direction; vec3 color; };
struct PointLight { vec3 position; vec3 color; };

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;

// 1 -> tone map + gamma here (direct to screen); 0 -> output linear HDR
// (for the bloom post-processing path).
uniform int uTonemap;

float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float d = (NdotH * NdotH) * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    vec3 r = max(vec3(1.0 - roughness), F0);
    return F0 + (r - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float shadowFactor(vec3 fragPos, vec3 N, vec3 L) {
    vec4 lp = uLightSpaceMatrix * vec4(fragPos, 1.0);
    vec3 proj = lp.xyz / lp.w;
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

vec3 brdf(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, vec3 F0,
          float metallic, float roughness) {
    vec3 H = normalize(V + L);
    float NDF = distributionGGX(N, H, roughness);
    float G = geometrySmith(N, V, L, roughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 numerator = NDF * G * F;
    float denom = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
    vec3 specular = numerator / denom;

    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    float NdotL = max(dot(N, L), 0.0);
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

void main() {
    vec3 fragPos = texture(gPosition, vUV).rgb;
    vec3 normal = texture(gNormal, vUV).rgb;
    vec3 albedo = texture(gAlbedo, vUV).rgb;
    vec3 mat = texture(gMaterial, vUV).rgb;
    float metallic = mat.r;
    float roughness = mat.g;
    float ao = mat.b;

    // Background pixels (no geometry written) -> leave black; the skybox is
    // composited over them afterwards via a depth blit.
    if (dot(normal, normal) < 0.01) {
        FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 N = normalize(normal);
    vec3 V = normalize(uViewPos - fragPos);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    vec3 Lo = vec3(0.0);

    // Directional light (shadowed)
    {
        vec3 L = normalize(-uDirLight.direction);
        vec3 c = brdf(N, V, L, uDirLight.color, albedo, F0, metallic, roughness);
        float shadow = shadowFactor(fragPos, N, L);
        Lo += (1.0 - shadow) * c;
    }

    // Point lights
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointLights[i].position - fragPos;
        float dist = length(toLight);
        vec3 L = toLight / dist;
        vec3 radiance = uPointLights[i].color / (dist * dist);
        Lo += brdf(N, V, L, radiance, albedo, F0, metallic, roughness);
    }

    // Ambient via image-based lighting
    vec3 F = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
    vec3 kD = (1.0 - F) * (1.0 - metallic);
    vec3 irradiance = texture(uIrradianceMap, N).rgb;
    vec3 diffuse = irradiance * albedo;
    vec3 R = reflect(-V, N);
    vec3 prefiltered =
        textureLod(uPrefilterMap, R, roughness * uMaxReflectionLod).rgb;
    vec2 envBRDF = texture(uBrdfLUT, vec2(max(dot(N, V), 0.0), roughness)).rg;
    vec3 specular = prefiltered * (F * envBRDF.x + envBRDF.y);
    vec3 ambient = (kD * diffuse + specular) * ao;

    vec3 color = ambient + Lo;

    if (uTonemap == 1) {
        // ACES tone map + gamma (matches the forward path).
        color = (color * (2.51 * color + 0.03)) /
                (color * (2.43 * color + 0.59) + 0.14);
        color = pow(color, vec3(1.0 / 2.2));
    }

    FragColor = vec4(color, 1.0);
}
