#version 450
layout(location = 0) in vec3 corner;
layout(set = 0, binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 tint;

float randomValue(inout uint seed) {
    seed = 1664525u * seed + 1013904223u;
    return float(seed >> 8) / 16777216.0;
}

void main() {
    uint seed = uint(corner.z) * 2654435769u;
    // Wrap the field around the moving camera so distant stars re-enter
    // behind the player. Keep nearby stars in world space for parallax.
    vec3 center;
    center.x = randomValue(seed);
    center.y = randomValue(seed);
    center.z = randomValue(seed);
    vec3 drift = (fract(center * 71.0) - 0.5) * 0.12 * ubo.fx.w;
    vec3 span = vec3(160.0, 56.0, 92.0);
    vec3 offset = mod(center * span + drift - ubo.fx.xyz, span) - span * 0.5;
    offset.z -= 29.0;
    float distanceToStar = length(offset);
    float roll = randomValue(seed);
    vec3 color;
    vec2 sizes;
    if (roll < 0.50) {
        color = vec3(0.90, 0.90, 1.00);
        sizes = vec2(0.026, 0.056);
    } else if (roll < 0.65) {
        color = vec3(0.60, 0.78, 1.00);
        sizes = vec2(0.034, 0.073);
    } else if (roll < 0.75) {
        color = vec3(1.00, 0.95, 0.65);
        sizes = vec2(0.035, 0.078);
    } else if (roll < 0.85) {
        color = vec3(1.00, 0.66, 0.32);
        sizes = vec2(0.042, 0.090);
    } else if (roll < 0.92) {
        color = vec3(1.00, 0.40, 0.40);
        sizes = vec2(0.045, 0.095);
    } else {
        color = vec3(1.0);
        sizes = vec2(0.070, 0.133);
    }
    float size = mix(sizes.x, sizes.y, randomValue(seed));
    float phase = randomValue(seed) * 6.283185;
    float twinkle = 0.65 + 0.35 * sin(ubo.fx.w * mix(0.4, 3.2, randomValue(seed)) + phase);
    float brightness = mix(0.25, 1.0, randomValue(seed)) * twinkle *
                       clamp(1.0 - (distanceToStar - 16.0) / 96.0, 0.2, 0.7);
    tint = vec4(color * brightness, (0.2 + brightness) * smoothstep(1.4, 4.0, distanceToStar)
                                      * (1.0 - smoothstep(85.0, 112.0, distanceToStar)));
    uv = corner.xy * 2.0;
    vec3 pos = mat3(ubo.model) * mat3(ubo.view) * offset;
    pos.xy += (uv - 0.5) * size;
    gl_Position = ubo.proj * vec4(pos, 1.0);
}
