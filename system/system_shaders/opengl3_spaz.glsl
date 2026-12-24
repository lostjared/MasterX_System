#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0);
    float distortionX = sin(normCoord.y * 10.0 + uTime * 3.0) * 0.05;
    float distortionY = cos(normCoord.x * 15.0 + uTime * 2.0) * 0.05;
    distortionX += sin(uTime * 5.0) * 0.02;
    distortionY += cos(uTime * 7.0) * 0.02;
    vec2 distortedCoord = normCoord + vec2(distortionX, distortionY);
    distortedCoord = (distortedCoord + 1.0) / 2.0;
    distortedCoord = clamp(distortedCoord, 0.0, 1.0);
    gl_FragColor = texture2D(uTex, distortedCoord);
}
