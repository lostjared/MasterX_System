#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float xDistort = cos(vUV.y * 10.0 + uTime) * 0.1;
    float yDistort = sin(vUV.x * 10.0 + uTime) * 0.1;
    float tanDistortX = tan(vUV.x * 5.0 + uTime) * 0.05;
    float tanDistortY = tan(vUV.y * 5.0 + uTime) * 0.05;
    vec2 distortedTC = vUV + vec2(xDistort + tanDistortX, yDistort + tanDistortY);
    distortedTC = fract(distortedTC);
    gl_FragColor = texture2D(uTex, distortedTC);
}
