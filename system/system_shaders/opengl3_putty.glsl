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
    float timeVar = uTime * 0.5;
    vec2 noise = vec2(
        pingPong(vUV.x + timeVar, 1.0),
        pingPong(vUV.y + timeVar, 1.0)
    );

    float stretchFactorX = 1.0 + 0.3 * sin(uTime + vUV.y * 10.0);
    float stretchFactorY = 1.0 + 0.3 * cos(uTime + vUV.x * 10.0);
    
    vec2 distortedUV = vec2(
        vUV.x * stretchFactorX + noise.x * 0.1,
        vUV.y * stretchFactorY + noise.y * 0.1
    );

    gl_FragColor = texture2D(uTex, distortedUV);
}
