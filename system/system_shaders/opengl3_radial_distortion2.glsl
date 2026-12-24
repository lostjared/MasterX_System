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
    vec2 uv = vUV - 0.5;
    float len = length(uv);
    float time_t = pingPong(uTime, 2.0) + 0.05;
    float radialDistortion = sin(len * 10.0 - uTime) * time_t;
    uv += uv * radialDistortion;
    float warpFactor = sin(uTime) * 0.5 + 0.5;
    vec2 warpedCoords;
    warpedCoords.x = pingPong(uv.x + uTime * 0.1, 1.0);
    warpedCoords.y = pingPong(uv.y + uTime * 0.1, 1.0);

    gl_FragColor = texture2D(uTex, warpedCoords + 0.5); //
}

