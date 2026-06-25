#version 330 core
// Procedural HDR sky used as the IBL environment (no external .hdr needed).
// Outputs linear-space radiance with a bright sun disc so the convolution and
// prefiltering steps have real high-dynamic-range energy to integrate.
in vec3 vLocalPos;
out vec4 FragColor;

uniform vec3 uSunDir;  // normalized direction TOWARD the sun

vec3 skyRadiance(vec3 dir)
{
    float t = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);

    vec3 zenith = vec3(0.18, 0.34, 0.72);
    vec3 horizon = vec3(0.72, 0.80, 0.92);
    vec3 ground = vec3(0.22, 0.20, 0.18);

    vec3 sky = (dir.y >= 0.0)
                   ? mix(horizon, zenith, pow(clamp(dir.y, 0.0, 1.0), 0.5))
                   : mix(horizon, ground, pow(clamp(-dir.y, 0.0, 1.0), 0.5));

    // Sun: tight bright disc + soft glow, in HDR range.
    float cosA = max(dot(dir, normalize(uSunDir)), 0.0);
    float disc = pow(cosA, 4000.0) * 60.0;
    float glow = pow(cosA, 24.0) * 1.5;
    vec3 sunColor = vec3(1.0, 0.95, 0.85);

    return sky + sunColor * (disc + glow);
}

void main()
{
    FragColor = vec4(skyRadiance(normalize(vLocalPos)), 1.0);
}
