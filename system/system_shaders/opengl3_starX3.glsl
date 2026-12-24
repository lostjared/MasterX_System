#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 pos = (uv - center) * 2.0;
    float angle = uTime;
    float cosA = cos(angle);
    float sinA = sin(angle);
    mat2 rotate = mat2(cosA, -sinA, sinA, cosA);
    pos = rotate * pos;
    float r = length(pos);
    float a = atan(pos.y, pos.x);
    float n = 5.0;
    float t = mod(a + 3.14159 / n, 2.0 * 3.14159 / n) * n / 2.0 / 3.14159;
    t = abs(t - 0.5);
    float time_t = mod(uTime, 10);
    gl_FragColor = texture2D(uTex, vUV * r * time_t * t); //vec2(vUV[0] * time_t * r, vUV[1] * time_t * t));
    //gl_FragColor = texture2D(uTex, sin(vUV * t));
}
