#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = (vUV * 2.0) - 1.0;
    float distance = length(uv);
    float phase = sin(uTime * 3.14159265);
    float scale = smoothstep(0.0, 1.0, phase);
    vec2 scaled_uv = uv / scale;
    scaled_uv = (scaled_uv + 1.0) * 0.5;
    scaled_uv = clamp(scaled_uv, 0.0, 1.0);
    gl_FragColor = texture2D(uTex, scaled_uv);
}
