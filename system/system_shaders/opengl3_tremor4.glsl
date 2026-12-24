#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 tremorEffect(vec2 uv, float baseFrequency, float baseAmplitude, float timeFactor) {
    float duration = mod(uTime, timeFactor);
    float frequency = baseFrequency * (1.0 + 0.5 * duration / timeFactor);
    float amplitude = baseAmplitude * (1.0 + 0.5 * duration / timeFactor);
    float tremorX = sin(uv.y * frequency + uTime * 10.0) * amplitude;
    float tremorY = cos(uv.x * frequency + uTime * 10.0) * amplitude;
    return uv + vec2(tremorX, tremorY);
}

void main() {
    vec2 uv = vUV;
    float baseFrequency = 20.0;
    float baseAmplitude = 0.01;
    float timeFactor = 5.0;
    uv = tremorEffect(uv, baseFrequency, baseAmplitude, timeFactor);
    vec4 texColor = texture2D(uTex, fract(uv));
    gl_FragColor = texColor;
}

