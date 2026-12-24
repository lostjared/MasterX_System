#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float t = sin(uTime) * 0.5 + 0.5;
    vec2 center = vec2(0.5, 0.5);
    vec2 normTC = vUV - center;
    float time_t = mod(sin(uTime * t), 25);
    vec2 squeezed = sin(normTC * time_t) * (1.0 - t) + center;
    vec4 texColor = texture2D(uTex, squeezed);
    gl_FragColor = texColor;
}
