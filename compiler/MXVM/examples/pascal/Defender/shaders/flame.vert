#version 450
layout(location = 0) in vec3 corner;
layout(set = 0, binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;

layout(location = 0) out vec3 flame;

void main() {
    // Two coaxial 40-segment cones in the starship's original OBJ space.
    float index = corner.z - 1.0;
    float angle = (mod(index, 40.0) + corner.x) * 6.283185 / 40.0;
    float radius = index < 40.0 ? 0.052 : 0.026;
    vec3 base = vec3(cos(angle) * radius, 0.040 + sin(angle) * radius, 0.555);
    vec3 position = mix(base, vec3(0.0, 0.040, 1.02), corner.y);
    vec3 centered = position - vec3(0.0, 0.1325, -0.01);
    flame = vec3((position.z - 0.555) / 0.55, (1.0 - corner.y) * (index < 40.0 ? 0.50 : 0.72), ubo.fx.w);
    gl_Position = ubo.proj * ubo.view * ubo.model * vec4(centered, 1.0);
}
