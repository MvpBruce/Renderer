#version 330 core
// Geometry pass: write per-pixel surface attributes into the G-buffer's
// multiple render targets instead of computing lighting here.
layout (location = 0) out vec3 gPosition;
layout (location = 1) out vec3 gNormal;
layout (location = 2) out vec4 gAlbedo;
layout (location = 3) out vec4 gMaterial;

in vec3 vFragPos;
in vec3 vNormal;
in vec2 vUV;

uniform vec3 uAlbedo;
uniform sampler2D uAlbedoTex;
uniform int uUseAlbedoTex;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;

void main()
{
    vec3 albedo = uAlbedo;
    if (uUseAlbedoTex == 1) albedo *= texture(uAlbedoTex, vUV).rgb;

    gPosition = vFragPos;
    gNormal = normalize(vNormal);
    gAlbedo = vec4(albedo, 1.0);
    gMaterial = vec4(uMetallic, uRoughness, uAO, 1.0);
}
