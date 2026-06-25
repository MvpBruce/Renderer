#version 330 core
// Combines the HDR scene with the blurred bloom, then tone maps + gamma.
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uScene;   // linear HDR scene color
uniform sampler2D uBloom;   // blurred bright pass
uniform float uBloomStrength;

void main()
{
    vec3 hdr = texture(uScene, vUV).rgb;
    vec3 bloom = texture(uBloom, vUV).rgb;
    vec3 color = hdr + bloom * uBloomStrength;

    // ACES tone map + gamma (same operator as the rest of the renderer).
    color = (color * (2.51 * color + 0.03)) /
            (color * (2.43 * color + 0.59) + 0.14);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
