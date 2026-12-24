#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main(void) {
    float time_t = pingPong(uTime, 7.0);
    vec2 uv = vUV - 0.5;
    float distance = length(uv);
    float pulse = 1.0 + 0.5 * sin(time_t * 2.0 + distance * 20.0);
    uv *= pulse;
    uv += sin(0.5 * time_t);
    gl_FragColor = texture2D(uTex, uv);
}
