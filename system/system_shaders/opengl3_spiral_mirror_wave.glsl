#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    normCoord.x = abs(normCoord.x);
    float dist = length(normCoord);
    float angle = atan(normCoord.y, normCoord.x);
    float spiralAmount = uTime;
    angle += spiralAmount;
    dist = mix(dist, 1.0 - dist, sin(spiralAmount * 0.5));
    vec2 spiralCoord = vec2(cos(angle), sin(angle)) * dist;
    float scale = 1.0 + sin(spiralAmount * 0.2) * 0.5;
    spiralCoord *= scale;
    spiralCoord = (spiralCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;

    float time_t = mod(uTime, 100);
    float waveScale = time_t;
    float speed = 16.0;
    float offset = sin(uTime * speed + spiralCoord.x * waveScale) * 0.05;
    vec2 tcOffset = vec2(spiralCoord.x, spiralCoord.y + offset);

    gl_FragColor = texture2D(uTex, tcOffset);
}
