#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 normTC = gl_FragCoord.xy / uResolution.xy;
    float diagonalDist = length(vec2(normTC.x + normTC.y - 1.0, normTC.x - normTC.y));

    float phase = sin(diagonalDist * 20.0 - uTime * 5.0);
    vec2 tcAdjusted = vUV + (normTC * 0.301 * phase);
    gl_FragColor = texture2D(uTex, tcAdjusted);
}
