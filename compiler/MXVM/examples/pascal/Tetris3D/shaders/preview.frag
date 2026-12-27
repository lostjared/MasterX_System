#version 450
layout(location = 0) in vec2 out_uv;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform sampler2D image;
void main() {
    color = texture(image, out_uv);
}
