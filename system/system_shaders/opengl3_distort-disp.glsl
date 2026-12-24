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

void main() {
    float displacement = pingPong(vUV.x * uResolution.x + uTime * 50.0, 20.0);
    vec2 distortedTC = vec2(
        atan(vUV.y - 0.5, vUV.x - 0.5) / 3.14159 + 0.5,
        vUV.y + sin(uTime * 2.0) * 0.02
    );
    distortedTC.x += displacement / uResolution.x;
    gl_FragColor = texture2D(uTex, sin(distortedTC * uTime));
}
