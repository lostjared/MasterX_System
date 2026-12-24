#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;

    float scrambleAmount = sin(uTime * 10.0) * 0.5 + 0.5;
    uv.x += sin(uv.y * 50.0 + uTime * 10.0) * scrambleAmount * 0.05;
    uv.y += cos(uv.x * 50.0 + uTime * 10.0) * scrambleAmount * 0.05;

    gl_FragColor = texture2D(uTex, uv);
}
