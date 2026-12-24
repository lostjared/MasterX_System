#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float cycle_time = mod(uTime, 5.0);
    float inflate = min(cycle_time * 0.4, 1.5);
    vec2 center = vec2(0.5, 0.5);
    float distance = length(vUV - center);
    float ripple = sin((distance - cycle_time) * 10.0) * 0.02;

    vec2 adjusted_tc = (vUV - center) * inflate + center + normalize(vUV - center) * ripple;
    gl_FragColor = texture2D(uTex, adjusted_tc);
}
