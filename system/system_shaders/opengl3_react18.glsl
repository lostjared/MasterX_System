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
    float glitchStrength = 0.05;
    vec2 glitch = vec2(
        pingPong(uTime * 10.0 + vUV.y * 20.0, 1.0) * glitchStrength,
        pingPong(uTime * 10.0 + vUV.x * 20.0, 1.0) * glitchStrength
    );
    vec2 displacedTc = vUV + glitch;
    gl_FragColor = texture2D(uTex, displacedTc);
}
