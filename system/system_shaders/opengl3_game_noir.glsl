#version 130
// High-contrast film noir black & white.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.30, 0.62, 0.08));
    lum = (lum - 0.5) * 1.45 + 0.5;
    lum = clamp(lum, 0.0, 1.0);
    vec2 v = vUV - 0.5;
    float vig = 1.0 - dot(v, v) * 1.4;
    gl_FragColor = vec4(vec3(lum) * vig, 1.0);
}
