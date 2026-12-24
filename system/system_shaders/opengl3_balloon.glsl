#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float dist = length(normCoord);
    float cycleDuration = 10.0;
    float cyclePhase = mod(uTime, cycleDuration) / cycleDuration;
    float effectPhase = cyclePhase < 0.5 ? cyclePhase * 2.0 : (1.0 - cyclePhase) * 2.0;
    float effectRadius = 0.75 * sin(effectPhase * 3.14159);
    if (dist < effectRadius) {
        float effectStrength = 10.0 - (dist / effectRadius);
        normCoord *= 1.0 + effectStrength * (effectRadius - dist) * sin(effectPhase * 3.14159);
    }
    vec2 finalCoord = (normCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;
    gl_FragColor = texture2D(uTex, finalCoord);
}
