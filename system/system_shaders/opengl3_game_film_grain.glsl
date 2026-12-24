#version 130
// Animated film grain overlay. Subtle, preserves detail.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float n = hash21(gl_FragCoord.xy + fract(uTime) * 1000.0);
    float grain = (n - 0.5) * 0.10;
    c += grain;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
