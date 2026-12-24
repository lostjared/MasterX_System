#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float waveStrength = 0.05;
    float waveFrequency = 3.0;
    vec2 wave = vec2(sin(normCoord.y * waveFrequency + uTime) * waveStrength,
                     cos(normCoord.x * waveFrequency + uTime) * waveStrength);

    normCoord += wave;
    float dist = length(normCoord);
    float angle = atan(normCoord.y, normCoord.x);\
    float spiralAmount = tan(uTime) * 3.0;
    angle += dist * spiralAmount;
    vec2 spiralCoord = vec2(cos(angle), sin(angle)) * dist;
    spiralCoord = (spiralCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;
    gl_FragColor = texture2D(uTex, spiralCoord);
}
