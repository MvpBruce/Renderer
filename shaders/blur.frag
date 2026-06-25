#version 330 core
// Separable Gaussian blur: run horizontally then vertically (ping-pong).
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uImage;
uniform int uHorizontal;

const float weight[5] =
    float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

void main()
{
    vec2 texel = 1.0 / textureSize(uImage, 0);
    vec3 result = texture(uImage, vUV).rgb * weight[0];

    if (uHorizontal == 1) {
        for (int i = 1; i < 5; ++i) {
            result += texture(uImage, vUV + vec2(texel.x * i, 0.0)).rgb *
                      weight[i];
            result += texture(uImage, vUV - vec2(texel.x * i, 0.0)).rgb *
                      weight[i];
        }
    } else {
        for (int i = 1; i < 5; ++i) {
            result += texture(uImage, vUV + vec2(0.0, texel.y * i)).rgb *
                      weight[i];
            result += texture(uImage, vUV - vec2(0.0, texel.y * i)).rgb *
                      weight[i];
        }
    }
    FragColor = vec4(result, 1.0);
}
