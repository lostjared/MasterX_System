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
    float warpFactor = sin(uTime) * 0.5 + 0.5;
    vec2 warpedCoords;
    warpedCoords.x = pingPong(vUV.x + uTime * 0.1, 1.0);
    warpedCoords.y = pingPong(vUV.y + uTime * 0.1, 1.0);
    gl_FragColor = texture2D(uTex, warpedCoords);
}
