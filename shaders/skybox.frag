#version 330 core
in vec3 vDir;
out vec4 FragColor;

uniform samplerCube uEnvMap;

void main()
{
    vec3 color = texture(uEnvMap, normalize(vDir)).rgb;

    // Match the scene: ACES tone map + gamma (the env map is linear HDR).
    color = (color * (2.51 * color + 0.03)) /
            (color * (2.43 * color + 0.59) + 0.14);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
