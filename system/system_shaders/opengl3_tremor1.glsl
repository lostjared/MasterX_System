#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 tremorEffect(vec2 uv, float frequency, float amplitude) {
    float tremorX = sin(uv.y * frequency + uTime * 5.0) * amplitude;
    float tremorY = cos(uv.x * frequency + uTime * 5.0) * amplitude;
    return uv + vec2(tremorX, tremorY);
}

void main() {
    vec2 uv = vUV;
    float frequency = 20.0;
    float amplitude = 0.01 + 0.01 * sin(uTime * 3.0);
    uv = tremorEffect(uv, frequency, amplitude);
    vec4 texColor = texture2D(uTex, fract(uv));
    gl_FragColor = texColor;
}

