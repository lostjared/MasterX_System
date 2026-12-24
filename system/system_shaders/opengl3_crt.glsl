#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    vec2 center = uv - 0.5;
    uv = uv + center * (0.1 * length(center));
    float scanline = sin(uv.y * uResolution.y * 0.75) * 0.05;
    vec3 offset = vec3(0.001, -0.001, 0.0) * scanline;
    vec3 texColor;
    texColor.r = texture2D(uTex, uv + vec2(offset.r, 0.0)).r;
    texColor.g = texture2D(uTex, uv + vec2(0.0, offset.g)).g;
    texColor.b = texture2D(uTex, uv + vec2(0.0, offset.b)).b;
    texColor *= (1.0 - scanline);
    gl_FragColor = vec4(texColor, 1.0);
}