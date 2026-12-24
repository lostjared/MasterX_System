#version 130
uniform float uTime;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform sampler2D uTex;
varying vec2 vUV;
float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main() {
    vec2 uv = vUV - 0.5;
    uv.y *= uResolution.y / uResolution.x;
    float intensity = pingPong(uTime, 10.0);
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);
    float swirl = sin(uTime * 0.5) * 0.5 + 0.5;
    angle += intensity * swirl * sin(radius * 10.0 + uTime);
    uv = vec2(cos(angle), sin(angle)) * radius;
    vec4 texColor = texture2D(uTex, uv + 0.5);
    gl_FragColor = texColor;
}

