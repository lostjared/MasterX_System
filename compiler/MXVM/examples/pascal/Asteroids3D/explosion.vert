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
    // One mesh per explosion. Each triangle covers a camera-facing sprite.
    int index = int(corner.z) - 1;
    int wave = index / 300;
    uint seed = uint(index + 1) * 2654435769u + uint(ubo.fx.y) * 1597334677u;
    float theta = randomValue(seed) * 6.283185;
    float phi = randomValue(seed) * 3.141593;
    vec3 direction = vec3(sin(phi) * cos(theta), sin(phi) * sin(theta), cos(phi));
    vec4 lowSize = vec4(0.72, 0.58, 0.43, 0.14);
    vec4 highSize = vec4(1.14, 0.86, 0.72, 0.43);
    vec4 highSpeed = vec4(60.0, 45.0, 35.0, 25.0);
    float speed = mix(40.0 - 10.0 * float(wave), highSpeed[wave], randomValue(seed));
    vec3 jitter;
    jitter.x = randomValue(seed);
    jitter.y = randomValue(seed);
    jitter.z = randomValue(seed);
    vec3 velocity = direction * speed + (jitter - 0.5) * 10.0;
    float life = 1.5 + 0.5 * float(wave) + randomValue(seed);
    float age = ubo.fx.x;
    float lifeRatio = age / life;
    if (lifeRatio >= 1.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        uv = vec2(0.0);
        tint = vec4(0.0);
        return;
    }
    // Sum the original 0.98 velocity decay and downward acceleration at 60 Hz.
    float ticks = age * 60.0;
    float dampedTime = (1.0 - pow(0.98, ticks)) / (60.0 * 0.02);
    vec3 position = direction * (0.8 + 0.05 * float(wave)) + velocity * dampedTime;
    position.y -= (age - dampedTime) * (0.5 / (60.0 * 0.02));
    float grow = min(age, life * 0.3) * 60.0;
    float size = mix(lowSize[wave], highSize[wave], randomValue(seed))
                 * pow(1.01, grow) * pow(0.99, ticks - grow);
    float alpha = clamp(min(lifeRatio, 1.0 - lifeRatio) * 5.0, 0.0, 1.0);
    tint = vec4(vec3(mix(0.9, 1.0, randomValue(seed))), age == 0.0 ? 0.1 : alpha);
    vec4 eye = ubo.view * ubo.model * vec4(position, 1.0);
    float c = cos(ubo.fx.z);
    float s = sin(ubo.fx.z);
    uv = corner.xy * 2.0;
    eye.xy = mat2(c, -s, s, c) * eye.xy + (uv - 0.5) * size;
    gl_Position = ubo.proj * eye;
}
