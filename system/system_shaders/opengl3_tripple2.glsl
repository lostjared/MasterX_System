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
    float distance = length(uv - center);
    float time_t = pingPong(uTime, 15.0) + 2.0;
    distance = sin(distance * time_t);
    
    uv.x += tan(distance * 20.0 - uTime * 2.0) * 0.02;
    uv.y += tan(distance * 20.0 - uTime * 2.0) * 0.02;

    gl_FragColor = texture2D(uTex, uv);
}
