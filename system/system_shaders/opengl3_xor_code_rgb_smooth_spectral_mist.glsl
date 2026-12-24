#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

uvec3 bytes(vec3 c) {
    return uvec3(clamp(floor(c * 255.0 + 0.5), 0.0, 255.0));
}

vec3 xorColor(vec3 a, vec3 b) {
    return vec3((bytes(a) ^ bytes(b)) & uvec3(255u)) / 255.0;
}

vec3 palette(float t) {
    return 0.55 + 0.45 * cos(6.2831853 * (t + vec3(0.06, 0.38, 0.71)));
}

vec3 crossBlur(vec2 uv, float radius) {
    vec2 px = radius / max(uResolution, vec2(1.0));
    vec3 sum = texture2D(uTex, uv).rgb * 4.0;
    sum += texture2D(uTex, uv + vec2(px.x, 0.0)).rgb;
    sum += texture2D(uTex, uv - vec2(px.x, 0.0)).rgb;
    sum += texture2D(uTex, uv + vec2(0.0, px.y)).rgb;
    sum += texture2D(uTex, uv - vec2(0.0, px.y)).rgb;
    return sum / 8.0;
}

void main(void) {
    vec3 fine = crossBlur(vUV, 1.5);
    vec3 medium = crossBlur(vUV, 4.0);
    vec3 wide = crossBlur(vUV, 9.0);
    float luminance = dot(medium, vec3(0.299, 0.587, 0.114));
    float mist = 0.5 + 0.5 * sin(vUV.x * 4.0 + vUV.y * 5.0 + uTime * 0.28);

    float phase = 1.6 + 0.5 * sin(uTime * 0.16);
    vec3 lowBits = xorColor(medium, wide * phase);
    vec3 highBits = xorColor(fine, medium * (phase + 0.35));
    vec3 blendedBits = mix(lowBits, highBits, smoothstep(0.2, 0.8, luminance));
    vec3 tint = palette(luminance * 0.7 + mist * 0.2 + uTime * 0.014);

    vec3 result = mix(fine, blendedBits, 0.25 + mist * 0.16);
    result = mix(result, sqrt(max(result, 0.0)) * tint, 0.32);
    result = mix(result, wide * tint, 0.12);
    gl_FragColor = vec4(clamp(result, 0.0, 1.0), texture2D(uTex, vUV).a);
}
