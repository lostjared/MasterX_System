#version 450
layout(location = 0) in vec2 corner;
layout(location = 1) in vec4 particleColor;
layout(location = 0) out vec4 color;

void main() {
    float radius = length(corner);
    if (radius > 1.0) discard;
    color = vec4(particleColor.rgb, particleColor.a * (1.0 - smoothstep(0.6, 1.0, radius)));
}
