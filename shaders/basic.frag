#version 330 core
in vec3 vNormal;
in vec3 vFragPos;
in vec2 vUV;
in vec4 vFragPosLightSpace;

out vec4 FragColor;

#define MAX_POINT_LIGHTS 4

struct DirLight {
    vec3 direction;   // direction the light travels
    vec3 color;
};

struct PointLight {
    vec3 position;
    vec3 color;
    float constant;
    float linear;
    float quadratic;
};

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;

uniform vec3 uViewPos;
uniform sampler2D uAlbedo;
uniform sampler2D uShadowMap;
uniform float uSpecularStrength;
uniform float uShininess;

float diffuseSpec(vec3 lightDir, vec3 N, vec3 V, out float spec)
{
    vec3 L = normalize(-lightDir);
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    spec = pow(max(dot(N, H), 0.0), uShininess);
    return diff;
}

// Returns 0 (fully lit) .. 1 (fully shadowed) using 3x3 PCF.
float shadowFactor(vec4 fragPosLightSpace, vec3 N, vec3 L)
{
    // Perspective divide -> [-1,1], then to [0,1] texture space.
    vec3 proj = fragPosLightSpace.xyz / fragPosLightSpace.w;
    proj = proj * 0.5 + 0.5;

    if (proj.z > 1.0) return 0.0;  // beyond far plane: treat as lit

    // Slope-scaled bias to fight shadow acne.
    float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0008);

    float shadow = 0.0;
    vec2 texel = 1.0 / textureSize(uShadowMap, 0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcf = texture(uShadowMap, proj.xy + vec2(x, y) * texel).r;
            shadow += (proj.z - bias > pcf) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main()
{
    vec3 albedo = texture(uAlbedo, vUV).rgb;
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vFragPos);

    vec3 result = 0.12 * albedo;  // ambient

    // Directional light (shadowed)
    {
        float spec;
        float diff = diffuseSpec(uDirLight.direction, N, V, spec);
        vec3 lit = diff * uDirLight.color * albedo +
                   uSpecularStrength * spec * uDirLight.color;
        vec3 L = normalize(-uDirLight.direction);
        float shadow = shadowFactor(vFragPosLightSpace, N, L);
        result += (1.0 - shadow) * lit;
    }

    // Point lights (no shadows in this stage)
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointLights[i].position - vFragPos;
        float d = length(toLight);
        float att = 1.0 / (uPointLights[i].constant +
                           uPointLights[i].linear * d +
                           uPointLights[i].quadratic * d * d);
        float spec;
        float diff = diffuseSpec(-toLight, N, V, spec);
        vec3 lit = diff * uPointLights[i].color * albedo +
                   uSpecularStrength * spec * uPointLights[i].color;
        result += lit * att;
    }

    FragColor = vec4(result, 1.0);
}
