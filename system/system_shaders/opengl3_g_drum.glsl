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
    vec2 tc_centered = vUV - center;
    float dist = length(tc_centered);
   vec2 dir = tc_centered / max(dist, 1e-6);
    float waveLength = 0.05;
    float amplitude = 0.02;
    float speed = 2.0;

    float ripple = sin((dist / waveLength - uTime * speed) * 6.2831853); // 2 * PI
    vec2 tc_displaced = vUV + dir * ripple * amplitude;
    vec4 texColor = texture2D(uTex, tc_displaced);
    gl_FragColor = texColor;
}

