#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 pos = vUV;
    float time_t = mod(uTime, 3.0);
    pos.x = 1.0-vUV.x;
    gl_FragColor = mix(texture2D(uTex, tan(vUV * time_t)), texture2D(uTex, tan(pos * time_t)), 0.5);
}
