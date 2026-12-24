#version 130
// 6-fold kaleidoscope combat overlay (slowly rotating).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 v = vUV - 0.5;
    float a = atan(v.y, v.x);
    float r = length(v);
    float seg = 3.14159 / 3.0;
    a = mod(a + uTime * 0.15, seg);
    a = abs(a - seg * 0.5);
    vec2 uv = vec2(cos(a), sin(a)) * r + 0.5;
    vec3 c = texture2D(uTex, uv).rgb;
    gl_FragColor = vec4(c, 1.0);
}
