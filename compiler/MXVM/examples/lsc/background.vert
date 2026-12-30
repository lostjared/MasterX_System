#version 450
layout(location = 0) in vec3 position;
layout(binding = 1) uniform Camera {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} camera;
layout(location = 0) out vec2 uv;

void main() {
    // Vulkan and WebGL use opposite vertical viewport directions.
    uv = 0.5 + 0.5 * vec2(position.x, -sign(camera.proj[1][1]) * position.y);
    gl_Position = vec4(position.xy, 0.99999, 1.0);
}
