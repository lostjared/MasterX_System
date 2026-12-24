#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 normPos = (gl_FragCoord.xy / uResolution.xy) * 2.0 - 1.0;
    float dist = length(normPos);
    float phase = sin(dist * 10.0 - uTime * 4.0);
    vec2 tcAdjusted = vUV + (normPos * 0.305 * phase);
    gl_FragColor = texture2D(uTex, tcAdjusted);
}
