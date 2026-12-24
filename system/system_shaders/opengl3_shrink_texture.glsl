#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    vec2 pos = uv - 0.5;
    float len = length(pos);
    
    vec2 ripple = pos * (0.6 / len) * sin(len * 2.0 - uTime * 1.0);
    uv += ripple * sin(0.3 * uTime);
    
    gl_FragColor = texture2D(uTex, uv);
}
