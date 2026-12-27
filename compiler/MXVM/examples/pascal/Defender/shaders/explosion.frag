#version 450
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 tint;
layout(binding = 0) uniform sampler2D particle;
layout(location = 0) out vec4 color;

void main() {
    if (max(uv.x, uv.y) > 1.0) discard;
    color = texture(particle, uv) * tint;
}
