#version 130
// 16-bit Sega Genesis style palette compression.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = floor(c * 8.0) / 7.0;
    c = clamp(c, 0.0, 1.0);
    c *= vec3(1.05, 0.98, 1.05);
    gl_FragColor = vec4(c, 1.0);
}
