#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

mat2 rotate(float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return mat2(c, -s, s, c);
}

vec2 mirror(vec2 uv) {
    return abs(mod(uv, 2.0) - 1.0);
}

void main() {
    vec2 uv = vUV - 0.5;
    uv = rotate(uTime * 0.5) * uv + 0.5;
    vec2 sectionSize = uResolution / vec2(2.0, 2.0);
    vec2 center = (floor(uv * vec2(2.0, 2.0)) + 0.5) * sectionSize / uResolution;
    uv = (uv - center) * uResolution.xy / sectionSize;
    float direction = mod(floor(center.x * 2.0) + floor(center.y * 2.0), 2.0) * 2.0 - 1.0;
    uv = rotate(direction * (uTime + length(center))) * uv;
    uv = mirror(uv);
    vec2 texCoord = (uv + 0.5) * sectionSize / uResolution + center;
    gl_FragColor = texture2D(uTex, texCoord);
}

