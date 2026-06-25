#version 330 core
// Extracts pixels brighter than a threshold for the bloom source.
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uScene;     // linear HDR scene color
uniform float uThreshold;

void main()
{
    vec3 c = texture(uScene, vUV).rgb;
    float luminance = dot(c, vec3(0.2126, 0.7152, 0.0722));
    FragColor = luminance > uThreshold ? vec4(c, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
}
