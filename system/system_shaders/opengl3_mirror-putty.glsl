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

    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    uv = uv - floor(uv);  

    float timeVar = uTime * 0.5;
    vec2 noise = vec2(
        pingPong(uv.x + timeVar, 1.0),
        pingPong(uv.y + timeVar, 1.0)
    );

    float stretchFactorX = 1.0 + 0.3 * sin(uTime + uv.y * 10.0);
    float stretchFactorY = 1.0 + 0.3 * cos(uTime + uv.x * 10.0);
    
    vec2 distortedUV = vec2(
        uv.x * stretchFactorX + noise.x * 0.1,
        uv.y * stretchFactorY + noise.y * 0.1
    );

    gl_FragColor = texture2D(uTex, distortedUV);
}
