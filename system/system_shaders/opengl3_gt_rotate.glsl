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
    vec2 center = vec2(0.5, 0.5);
    float angle = uTime;
    vec2 tc_centered = vUV - center;
    float cos_theta = cos(angle);
    float sin_theta = sin(angle);
    vec2 tc_rotated;
    tc_rotated.x = tc_centered.x * cos_theta - tc_centered.y * sin_theta;
    tc_rotated.y = tc_centered.x * sin_theta + tc_centered.y * cos_theta;

    tc_rotated += center;
    vec4 texColor = texture2D(uTex, tc_rotated);
    gl_FragColor = texColor;
}

