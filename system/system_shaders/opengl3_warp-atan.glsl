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
    float angle = atan(vUV.y - 0.5, vUV.x - 0.5);
    float modulatedTime = pingPong(uTime, 5.0);
    angle += modulatedTime;

    vec2 rotatedTC;
    rotatedTC.x = cos(angle) * (vUV.x - 0.5) - sin(angle) * (vUV.y - 0.5) + 0.5;
    rotatedTC.y = sin(angle) * (vUV.x - 0.5) + cos(angle) * (vUV.y - 0.5) + 0.5;

    float warpFactor = sin(uTime) * 0.5 + 0.5;
    vec2 warpedCoords;
    warpedCoords.x = pingPong(rotatedTC.x + uTime * 0.1, 1.0);
    warpedCoords.y = pingPong(rotatedTC.y + uTime * 0.1, 1.0);

    gl_FragColor = texture2D(uTex, warpedCoords);
}
