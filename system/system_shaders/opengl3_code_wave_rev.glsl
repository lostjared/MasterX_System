#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;
void main(void) {
    float yPos = 1.0 - (gl_FragCoord.y / uResolution.y);
    float wavePhase = sin(yPos * 10.0 + uTime * 2.0);
    
    vec2 tcAdjusted = vUV + vec2(0, wavePhase * 0.305);
    gl_FragColor = texture2D(uTex, tcAdjusted);
}
