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
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5);
    uv -= center;
    float dist = length(uv);
    float time_t = pingPong(uTime, 10.0);
    float pinchAmount = 1.5 * sin(time_t);
    float radius = 0.5;
    if (dist < radius) {
        uv *= 1.0 - (pinchAmount * (1.0 - dist / radius));
    }
    
    uv += center;
    gl_FragColor = texture2D(uTex, uv);
}
