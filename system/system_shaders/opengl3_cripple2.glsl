#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    vec2 center = uResolution * 0.5;
    float distance = length(uv * uResolution - center);
    distance = sin(distance * uTime);
    float ripple = 0.05 * cos(distance * 10.0 - uTime * 5.0);
    uv += ripple;
    gl_FragColor = texture2D(uTex, uv);
}
