#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) {
    return fract(sin(n) * 43758.5453123);
}

vec2 random2(vec2 st) {
    st = vec2(dot(st, vec2(127.1, 311.7)),
              dot(st, vec2(269.5, 183.3)));
    return -1.0 + 2.0 * fract(sin(st) * 43758.5453123);
}

vec2 smoothRandom2(float t) {
    float t0 = floor(t);
    float t1 = t0 + 1.0;
    vec2 rand0 = random2(vec2(t0));
    vec2 rand1 = random2(vec2(t1));
    float mix_factor = fract(t);
    return mix(rand0, rand1, smoothstep(0.0, 1.0, mix_factor));
}

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float time_t = pingPong(uTime, 15.0) + 1.0;
    float wave = sin(uv.x * 10.0 + time_t * 2.0) * 0.1;
    vec2 random_direction = smoothRandom2(time_t) * 0.5;
    float expand = 0.5 + 0.5 * sin(time_t * 2.0);
    vec2 spiral_uv = uv * expand + random_direction;
    float angle = atan(spiral_uv.y + wave, spiral_uv.x) + time_t * 2.0;
    vec3 rainbow_color = rainbow(angle / (2.0 * 3.14159));

    vec4 original_color = texture2D(uTex, vUV);
    vec4 colorLeft = texture2D(uTex, vUV + vec2(-1.0 / uResolution.x, 0.0));
    vec4 colorRight = texture2D(uTex, vUV + vec2(1.0 / uResolution.x, 0.0));
    vec4 colorUp = texture2D(uTex, vUV + vec2(0.0, 1.0 / uResolution.y));
    vec4 colorDown = texture2D(uTex, vUV + vec2(0.0, -1.0 / uResolution.y));
    vec4 avgColor = (original_color + colorLeft + colorRight + colorUp + colorDown) / 5.0;

    vec3 blended_color = mix(avgColor.rgb, rainbow_color, 0.5);
    gl_FragColor = vec4(sin(blended_color * time_t), original_color.a);
}
