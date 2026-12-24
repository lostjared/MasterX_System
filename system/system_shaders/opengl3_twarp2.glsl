#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float warpX = tan(uv.y * 10.0 + uTime) * 0.1;
    float warpY = tan(uv.x * 10.0 + uTime) * 0.1;
    uv.x += warpX;
    uv.y += warpY;
    gl_FragColor = texture2D(uTex, sin(uv * uTime));
}

