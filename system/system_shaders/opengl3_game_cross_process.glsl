#version 130
// Cross-process: cyan shadows + yellow highlights, classic indie-film grade.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 sh = c + vec3(-0.05, 0.02, 0.10) * (1.0 - lum);
    vec3 hi = sh + vec3(0.10, 0.08, -0.06) * lum;
    hi = (hi - 0.5) * 1.12 + 0.5;
    gl_FragColor = vec4(clamp(hi, 0.0, 1.0), 1.0);
}
