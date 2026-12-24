#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float foldAmount = sin(uTime * 3.14159);
    vec2 foldedTC = vec2(vUV.x, abs(foldAmount * (vUV.y - 0.5)) + 0.5 * sign(foldAmount));
    gl_FragColor = texture2D(uTex, foldedTC);
}
