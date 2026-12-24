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

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float wave = sin(uv.x * 10.0 + uTime * 2.0) * 0.1;
    vec2 random_direction = smoothRandom2(uTime) * 0.5;
    float expand = 0.5 + 0.5 * sin(uTime * 2.0);
    vec2 spiral_uv = uv * expand + random_direction;
    float angle = atan(spiral_uv.y + wave, spiral_uv.x) + uTime * 2.0;
    vec3 rainbow_color = rainbow(angle / (2.0 * 3.14159));
    vec4 original_color = texture2D(uTex, vUV);
    vec3 blended_color = mix(original_color.rgb, rainbow_color, 0.5);
    float time_t = mod(uTime, 30.0);

    vec2 normPos = (gl_FragCoord.xy / uResolution.xy) * 2.0 - 1.0;
    float dist = length(normPos);
    float phase = sin(dist * 10.0 - uTime * 4.0);
    vec2 tcAdjusted = vUV + (normPos * 0.305 * phase);
    vec4 adjusted_color = texture2D(uTex, tcAdjusted);

    vec3 final_color = mix(blended_color, adjusted_color.rgb, 0.5);

    gl_FragColor = vec4(sin(final_color * time_t), original_color.a);
}
