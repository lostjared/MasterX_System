#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float zoomFactor = 0.5 + 0.5 * sin(uTime);
    float angle = uTime;
    vec2 center = vec2(0.5, 0.5);
    vec2 dir = vUV - center;
    float cosAngle = cos(angle);
    float sinAngle = sin(angle);
    vec2 rotatedTc = vec2(
        cosAngle * dir.x - sinAngle * dir.y,
        sinAngle * dir.x + cosAngle * dir.y
    ) * zoomFactor + center;
    gl_FragColor = texture2D(uTex, rotatedTc);
}
