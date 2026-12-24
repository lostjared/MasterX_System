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

    float time_t =  pingPong(uTime, 10);
    
    float scrambleAmount = sin(uTime * 10.0) * 0.5 + 0.5;
    
    scrambleAmount = cos(scrambleAmount * time_t);
    
    uv.x += sin(uv.y * 50.0 + uTime * 10.0) * scrambleAmount * 0.05;
    uv.y += cos(uv.x * 50.0 + uTime * 10.0) * scrambleAmount * 0.05;

    gl_FragColor = texture2D(uTex, tan(uv * time_t));
}
