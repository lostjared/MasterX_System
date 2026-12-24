#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5);
    float distance = length(uv - center);

    uv.x += tan(distance * 20.0 - uTime * 2.0) * 0.02;
    uv.y += tan(distance * 20.0 - uTime * 2.0) * 0.02;

    gl_FragColor = texture2D(uTex, uv);
}
