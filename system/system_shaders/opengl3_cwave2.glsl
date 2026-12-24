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
    vec2 uv = vUV * uResolution;
    uv -= 0.5 * uResolution;
    float dist = length(uv);
    float angle = atan(uv.y, uv.x);
    float time_t = pingPong(uTime, 20.0);
    float wave = sin(dist * 10.0 - uTime * 5.0 + angle * 5.0);
    wave = sin(wave * time_t);
    
    vec4 texColor = texture2D(uTex, vUV);
    
    gl_FragColor = texColor * (0.5 + 0.5 * wave);
}

