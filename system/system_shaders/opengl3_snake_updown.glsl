#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * uResolution;
    float wave = sin(uv.y * 0.05 + uTime * 2.0) * 0.05;
    vec2 shiftedUV = vec2(uv.x + wave * uResolution.x, uv.y);
    vec4 texColor = texture2D(uTex, shiftedUV / uResolution);
    gl_FragColor = texColor;
}
