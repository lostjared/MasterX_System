#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV;
    float centerY = 0.5 + 0.25 * sin(uTime);
    float shiftAmount = 0.1 * sin(uTime);

    if (uv.y > centerY) {
        uv.x += shiftAmount;
    } else {
        uv.x -= shiftAmount;
    }

    vec4 baseColor = texture2D(uTex, uv);
    gl_FragColor = baseColor;
}
