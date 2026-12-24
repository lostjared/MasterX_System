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

    vec2 warpedCoords2;
    warpedCoords2.x = pingPong(rotatedTC.x + uTime * 0.3, 1.0);
    warpedCoords2.y = pingPong(rotatedTC.y + uTime * 0.3, 1.0);

    vec2 warpedCoords3;
    warpedCoords3.x = pingPong(rotatedTC.x + uTime * 0.6, 1.0);
    warpedCoords3.y = pingPong(rotatedTC.y + uTime * 0.6, 1.0);


    gl_FragColor.r = texture2D(uTex, warpedCoords).r;
    gl_FragColor.g = texture2D(uTex, warpedCoords2).g;
    gl_FragColor.b  = texture2D(uTex, warpedCoords3).b;
    gl_FragColor.a = 1.0;
}

