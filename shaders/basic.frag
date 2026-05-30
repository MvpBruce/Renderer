#version 330 core
in vec3 vNormal;
in vec3 vFragPos;
in vec2 vUV;

out vec4 FragColor;

#define MAX_POINT_LIGHTS 4

struct DirLight {
    vec3 direction;   // direction the light travels
    vec3 color;
};

struct PointLight {
    vec3 position;
    vec3 color;
    // attenuation = 1 / (constant + linear*d + quadratic*d^2)
    float constant;
    float linear;
    float quadratic;
};

uniform DirLight uDirLight;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;

uniform vec3 uViewPos;
uniform sampler2D uAlbedo;
uniform float uSpecularStrength;
uniform float uShininess;

vec3 shade(vec3 lightDir, vec3 lightColor, vec3 N, vec3 V, vec3 albedo)
{
    vec3 L = normalize(-lightDir);
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), uShininess);
    vec3 diffuse = diff * lightColor * albedo;
    vec3 specular = uSpecularStrength * spec * lightColor;
    return diffuse + specular;
}

void main()
{
    vec3 albedo = texture(uAlbedo, vUV).rgb;
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vFragPos);

    vec3 result = 0.12 * albedo;  // ambient

    // Directional light
    result += shade(uDirLight.direction, uDirLight.color, N, V, albedo);

    // Point lights with distance attenuation
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointLights[i].position - vFragPos;
        float d = length(toLight);
        float att = 1.0 / (uPointLights[i].constant +
                           uPointLights[i].linear * d +
                           uPointLights[i].quadratic * d * d);
        vec3 contrib = shade(-toLight, uPointLights[i].color, N, V, albedo);
        result += contrib * att;
    }

    FragColor = vec4(result, 1.0);
}
