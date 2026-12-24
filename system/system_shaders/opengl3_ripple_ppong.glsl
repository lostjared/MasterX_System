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
    vec2 center = uResolution / 2.0;
    vec2 uv = vUV * uResolution;
    float distanceFromCenter = length(uv - center);

    float rippleSpeed = 2.0;
    float rippleFrequency = 20.0;

    float time = uTime * rippleSpeed;
    float wave = sin(pingPong(distanceFromCenter + time, rippleFrequency));

    float warpStrength = 0.05;
    float warpFrequency = 5.0;
    vec2 warp = vec2(sin(uv.y * warpFrequency + time), sin(uv.x * warpFrequency + time)) * warpStrength;

    vec2 rippleUV = vUV + normalize(uv - center) * wave * 0.01 + warp;

    gl_FragColor = texture2D(uTex, rippleUV);
}
