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
    float trailLength = 1.0;
    float trailOffset = 0.05 * pingPong(uTime, trailLength);
    vec2 offset = vec2(sin(uTime), cos(uTime)) * trailOffset;
    vec4 shadowColor = texture2D(uTex, vUV - offset);
    vec4 currentColor = texture2D(uTex, vUV);
    gl_FragColor = mix(currentColor, shadowColor, 0.5);
}
