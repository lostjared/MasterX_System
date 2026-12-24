#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;

    float glitchStrength = sin(uTime * 10.0) * 0.1;
    float glitchOffsetX = fract(sin(dot(uv, vec2(12.9898, 78.233))) * 43758.5453) * glitchStrength;
    float glitchOffsetY = fract(cos(dot(uv, vec2(4.898, 7.23))) * 23421.6312) * glitchStrength;

    uv.x += glitchOffsetX;
    uv.y += glitchOffsetY;

    vec4 colorA = texture2D(uTex, uv);
    vec4 colorB = texture2D(uTex, uv + vec2(0.01 * sin(uTime * 50.0), 0.01 * cos(uTime * 50.0)));

    float noise = fract(sin(dot(uv, vec2(12.9898, 78.233))) * 43758.5453);
    gl_FragColor = mix(colorA, colorB, noise);
}
