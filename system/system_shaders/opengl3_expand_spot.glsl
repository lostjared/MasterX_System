#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float rand(float seed) {
    return fract(sin(seed) * 43758.5453123);
}

vec2 randomPos(float seed) {
    return vec2(rand(seed), rand(seed + 1.0));
}

vec2 expand(vec2 pos, vec2 center) {
    float t = mod(uTime, 4.0);
    float scale = abs(sin(t * 3.14159 / 2.0));
    return mix(center, pos, scale);
}

void main(void) {
    float cycle = floor(uTime / 4.0);
    vec2 center = randomPos(cycle);
    vec2 pos = expand(vUV, center);
    vec4 tcolor = texture2D(uTex, pos);
    gl_FragColor = tcolor;
}
