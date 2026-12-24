#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;

    float scrambleAmountX = sin(uTime * 20.0) * 0.5 + 0.5;
    float scrambleAmountY = cos(uTime * 20.0) * 0.5 + 0.5;

    uv.x += sin(uv.y * 100.0 + uTime * 20.0) * scrambleAmountX * 0.1;
    uv.y += cos(uv.x * 100.0 + uTime * 20.0) * scrambleAmountY * 0.1;

    vec2 noise = vec2(
        sin(uTime + uv.y * 50.0) * 0.05,
        cos(uTime + uv.x * 50.0) * 0.05
    );

    uv += noise;

    gl_FragColor = texture2D(uTex, uv);
}
