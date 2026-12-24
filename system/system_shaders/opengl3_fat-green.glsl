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
    vec2 new_tc = center + dir;

    vec4 original_color = texture2D(uTex, vUV);
    vec4 stretched_color = texture2D(uTex, center + vec2(dir.x / stretch_factor, dir.y));

    gl_FragColor = vec4(original_color.r, stretched_color.g, original_color.b, original_color.a);
}
