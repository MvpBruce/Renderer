#version 330 core
// Fullscreen visualization of one G-buffer target (uses brdf.vert for the quad).
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uTex;
uniform int uMode;   // 1=albedo, 2=normal, 3=position

void main()
{
    vec3 c = texture(uTex, vUV).rgb;
    if (uMode == 2)
        c = c * 0.5 + 0.5;          // normals: [-1,1] -> [0,1]
    else if (uMode == 3)
        c = fract(c * 0.25);        // positions: wrap into a visible pattern
    FragColor = vec4(c, 1.0);
}
