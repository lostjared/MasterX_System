#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

vec3 color_palette(float t) {
    vec3 a = vec3(0.5, 0.45, 0.5);
    vec3 b = vec3(0.6, 0.72, 0.95);
    vec3 c = vec3(0.85, 0.2, 0.25);
    vec3 d = vec3(0.3, 0.15, 0.2);
    return a + b * cos(TAU * (c * t + d)) - vec3(0.08) * sin(uTime * 0.3) +
           (t > 0.8 ? vec3(0.1) : vec3(0));
}

void main(void) {
    vec4 col = texture2D(uTex, vUV);
    gl_FragColor = vec4(col.rgb * color_palette(uTime), col.a);
}