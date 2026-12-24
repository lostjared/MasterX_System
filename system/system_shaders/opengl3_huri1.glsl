#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 vortexDistortion(vec2 uv, float time) {
    vec2 center = vec2(0.5, 0.5);
    vec2 offset = uv - center;
    float distance = length(offset);
    float angle = atan(offset.y, offset.x) + sin(time + distance * 10.0) * 
0.5;
    return center + vec2(cos(angle), sin(angle)) * distance;
}

vec2 rotateX(vec2 uv, float angle) {
    float cosA = cos(angle);
    float sinA = sin(angle);
    uv -= 0.5;
    uv = vec2(uv.x, cosA * uv.y - sinA * uv.x);
    uv += 0.5;
    return uv;
}

void main(void) {
    vec2 uv = vUV;
    uv = rotateX(uv, uTime);
    uv = vortexDistortion(uv, uTime);
    vec4 texColor = texture2D(uTex, uv);
    gl_FragColor = texColor;
}

