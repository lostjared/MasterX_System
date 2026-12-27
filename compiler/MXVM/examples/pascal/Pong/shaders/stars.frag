#version 450
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 starColor;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform sampler2D texSampler;

void main() {
    color = texture(texSampler, uv) * starColor;
    if (color.a < 0.01) discard;
}
