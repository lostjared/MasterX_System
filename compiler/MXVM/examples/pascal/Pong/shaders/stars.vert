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

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 starColor;

vec3 temperatureColor(float t) {
    if (t < 3700.0) return vec3(1.0, t / 3700.0 * 0.6, 0.0);
    if (t < 5200.0) return mix(vec3(1, 0.6, 0), vec3(1, 1, 0.3), (t - 3700.0) / 1500.0);
    if (t < 6000.0) return vec3(1, 1, (t - 5200.0) / 800.0 * 0.7);
    if (t < 7500.0) return vec3(1, 1, 0.7 + (t - 6000.0) / 5000.0);
    return vec3(0.7, 0.8, 1.0) + vec3(-0.4, 0.2, 0) * ((t - 7500.0) / 10000.0);
}

void main() {
    uint seed = uint(position.z) * 2654435761u;
    float theta = sampleValue(seed) * 6.2831853;
    float z = sampleValue(seed) * 2.0 - 1.0;
    float radius = 50.0 + sampleValue(seed) * 150.0;
    vec3 star = radius * vec3(sqrt(1.0 - z*z) * vec2(cos(theta), sin(theta)), z);
    float time = ubo.fx.z;
    vec3 drift;
    drift.x = sampleValue(seed);
    drift.y = sampleValue(seed);
    drift.z = sampleValue(seed);
    star += time * (drift - 0.5) * 0.002;
    float kind = sampleValue(seed);
    float m = sampleValue(seed);
    float t = sampleValue(seed);
    float magnitude = kind < 0.05 ? -1.0 + 3.0*m : kind < 0.3 ? 2.0 + 2.0*m : 4.0 + 2.5*m;
    float temperature = kind < 0.05 ? 3000.0 + 2000.0*t :
                        kind < 0.3 ? 4000.0 + 4000.0*t : 2500.0 + 1500.0*t;
    float twinkle = 0.7 + 0.3 * sin(time * (0.5 + 2.5 * sampleValue(seed)));
    float size = clamp(15.0 - 2.0*magnitude, 1.0, 25.0) * twinkle;
    if (magnitude < 3.0 && sampleValue(seed) < 0.3) size *= 1.2;
    float glow = 0.9 + 0.1 * sin(time + dot(star, vec3(12.9898, 78.233, 37.719)));
    starColor = vec4(temperatureColor(temperature) * glow,
                     clamp(0.9 - magnitude / 6.5, 0.0, 1.0) * twinkle);
    uv = position.xy * 0.5 + 0.5;

    // The star camera uses a 60 degree field of view and a more distant far plane.
    vec3 eye = (ubo.view * vec4(boardRotation() * star, 1.0)).xyz;
    vec2 axes = vec2(ubo.proj[0][0], ubo.proj[1][1]) / abs(ubo.proj[1][1]);
    float depth = -eye.z;
    vec2 clip = axes * (eye.xy * 1.7320508 + position.xy * size * depth / ubo.fx.w);
    gl_Position = vec4(clip, depth * 0.99999, depth);
}
