#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 normPos = gl_FragCoord.xy / uResolution.xy;
    float cycle = sin(uTime * 0.5);
    float movingPhase = normPos.x + cycle;
    float phase = sin(movingPhase * 10.0 - uTime * 2.0);
    vec2 tcAdjusted = vUV + (vec2(phase, 0) * 0.302);
    gl_FragColor = texture2D(uTex, tcAdjusted);
}
