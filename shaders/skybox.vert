#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 uProjection;
uniform mat4 uView;  // view matrix with translation removed

out vec3 vDir;

void main()
{
    vDir = aPos;
    vec4 pos = uProjection * uView * vec4(aPos, 1.0);
    // Force depth to 1.0 (z = w) so the skybox sits behind everything.
    gl_Position = pos.xyww;
}
