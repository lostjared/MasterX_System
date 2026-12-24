#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float inflate = abs(sin(uTime * 10.0)) * 0.5 + 0.5;
    vec2 adjusted_tc = (vUV - 0.5) * vec2(inflate, inflate) + 0.5;
    gl_FragColor = texture2D(uTex, adjusted_tc);
}
