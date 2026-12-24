#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    vec2 pixelSize = vec2(0.01, 0.01);
    uv = floor(uv / pixelSize) * pixelSize;
    gl_FragColor = texture2D(uTex, uv);
}
