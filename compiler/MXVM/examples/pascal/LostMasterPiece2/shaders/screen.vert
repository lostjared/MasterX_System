#version 450
layout(location=0) in vec3 position;
layout(binding=1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;
layout(location=0) out vec2 tc;
layout(location=1) out vec4 params;
void main() {
    tc = vec2(position.x, -position.y) * 0.5 + 0.5;
    params = ubo.fx;
    gl_Position = vec4(position.x, position.y * sign(ubo.proj[1][1]), 0.9999, 1.0);
}
