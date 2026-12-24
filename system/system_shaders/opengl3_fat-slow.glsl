#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 center = vec2(0.5, 0.5);
    vec2 dir = vUV - center;
    float stretch_factor = 1.0 + 0.5 * abs(sin(uTime * 3.14));
    dir.x /= stretch_factor;
    vec2 new_tc = center + dir;
    gl_FragColor = texture2D(uTex, new_tc);
}
