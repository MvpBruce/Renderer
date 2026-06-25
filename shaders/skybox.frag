#version 330 core
in vec3 vDir;
out vec4 FragColor;

uniform samplerCube uEnvMap;
uniform int uTonemap;  // 1 -> tone map here; 0 -> output linear HDR (bloom path)

void main()
{
    vec3 color = texture(uEnvMap, normalize(vDir)).rgb;

    if (uTonemap == 1) {
        // Match the scene: ACES tone map + gamma (the env map is linear HDR).
        color = (color * (2.51 * color + 0.03)) /
                (color * (2.43 * color + 0.59) + 0.14);
        color = pow(color, vec3(1.0 / 2.2));
    }

    FragColor = vec4(color, 1.0);
}
