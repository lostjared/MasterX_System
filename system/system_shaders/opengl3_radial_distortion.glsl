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
    float timeVar = uTime * 0.5;
    vec2 noise = vec2(
        pingPong(warpedCoords.x + timeVar, 1.0),
        pingPong(warpedCoords.y + timeVar, 1.0)
    );

    float stretchFactorX = 1.0 + 0.3 * sin(uTime + warpedCoords.y * 10.0);
    float stretchFactorY = 1.0 + 0.3 * cos(uTime + warpedCoords.x * 10.0);
    
    vec2 finalUV = vec2(
        warpedCoords.x * stretchFactorX + noise.x * 0.1,
        warpedCoords.y * stretchFactorY + noise.y * 0.1
    );

    gl_FragColor = texture2D(uTex, finalUV + 0.5);
}
