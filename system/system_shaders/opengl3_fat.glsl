#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 center = vec2(0.5, 0.5);
    vec2 dir = vUV - center;
    float factor = 0.5;
    dir.x *= factor;
    vec2 new_tc = center + dir;
    gl_FragColor = texture2D(uTex, new_tc);
}

