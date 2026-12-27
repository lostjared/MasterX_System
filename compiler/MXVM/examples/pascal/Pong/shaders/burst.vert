#version 450
layout(location = 0) in vec3 position;
layout(binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;

mat3 boardRotation() {
    float sx = sin(ubo.fx.x), cx = cos(ubo.fx.x);
    float sy = sin(ubo.fx.y), cy = cos(ubo.fx.y);
    return mat3(1, 0, 0, 0, cx, sx, 0, -sx, cx) *
           mat3(cy, 0, -sy, 0, 1, 0, sy, 0, cy);
}

float sampleValue(inout uint seed) {
    seed = seed * 747796405u + 2891336453u;
    uint word = ((seed >> ((seed >> 28u) + 4u)) ^ seed) * 277803737u;
    return float(((word >> 22u) ^ word) >> 8u) / 16777216.0;
}

layout(location = 0) out vec2 corner;
layout(location = 1) out vec4 particleColor;

void main() {
    float age = ubo.fx.z;
    float direction = sign(ubo.fx.w);
    uint seed = uint(position.z + abs(ubo.fx.w) * 35.0) * 2654435761u;
    vec3 velocity;
    velocity.x = direction * (0.5 + floor(sampleValue(seed) * 50.0) / 10.0);
    velocity.y = (floor(sampleValue(seed) * 60.0) - 30.0) / 30.0;
    velocity.z = (floor(sampleValue(seed) * 40.0) - 20.0) / 40.0;
    vec3 world = ubo.model[3].xyz + age * velocity - vec3(0, age * age, 0);
    vec4 clip = ubo.proj * ubo.view * vec4(boardRotation() * world, 1.0);
    vec2 axes = vec2(ubo.proj[0][0], ubo.proj[1][1]) / abs(ubo.proj[1][1]);
    clip.xy += position.xy * axes * (8.0 / ubo.model[0][0]) * clip.w;
    gl_Position = clip;
    corner = position.xy;
    vec3 tint = direction > 0.0 ? vec3(0.3, 0.6, 1.0) : vec3(1.0, 0.3, 0.3);
    particleColor = vec4(tint * 1.5, max(0.6 - 1.5 * age, 0.0));
}
