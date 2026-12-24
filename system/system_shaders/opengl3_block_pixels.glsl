#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main() {
    float size = mod(uTime, 30);
    float pixelSize = 1.5 * size;
    vec2 pixelCount = uResolution / pixelSize;
    vec2 pixelatedTC = floor(vUV * pixelCount) / pixelCount;
    gl_FragColor = texture2D(uTex, pixelatedTC);
}
