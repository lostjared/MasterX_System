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
    float dispersionScale = 0.02;
    vec2 dispersionOffset = normPos * dist * dispersionScale;
    vec2 tcAdjustedR = tcAdjusted + dispersionOffset * (-1.0);
    vec2 tcAdjustedG = tcAdjusted;
    vec2 tcAdjustedB = tcAdjusted + dispersionOffset * 1.0;
    float r = texture2D(uTex, tcAdjustedR).r;
    float g = texture2D(uTex, tcAdjustedG).g;
    float b = texture2D(uTex, tcAdjustedB).b;
    gl_FragColor = vec4(r, g, b, 1.0);
}

