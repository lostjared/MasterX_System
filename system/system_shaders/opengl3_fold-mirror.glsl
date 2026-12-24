#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float mirrorAmount = sin(uTime * 3.14159);
    vec2 mirroredTC = vec2(abs(mirrorAmount * (vUV.x - 0.5)) + 0.5 * sign(mirrorAmount), vUV.y);
    gl_FragColor = texture2D(uTex, mirroredTC);
}
