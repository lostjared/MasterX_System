#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float pixelSize = 0.01;
    uv = floor(uv / pixelSize) * pixelSize;
    vec4 texColor = texture2D(uTex, uv);
    vec3 paletteColor = floor(texColor.rgb * 31.0) / 31.0;
    gl_FragColor = vec4(paletteColor, texColor.a);
}
