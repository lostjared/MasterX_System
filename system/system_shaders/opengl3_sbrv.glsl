#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV;

    float blockSize = 0.1 + 0.05 * sin(uTime * 2.0);
    float blockY = floor(uv.y / blockSize) * blockSize;

    vec2 resizedUV = vec2(uv.x, blockY + mod(uv.y, blockSize) * (0.5 + 0.5 * sin(uTime + blockY * 10.0)));

    vec4 texColor = texture2D(uTex, resizedUV);
    gl_FragColor = texColor;
}

