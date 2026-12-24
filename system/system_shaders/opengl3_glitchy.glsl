#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float glitchFactorX = sin(uTime * 10.0 + uv.y * 20.0) * 0.1;
    float glitchFactorY = cos(uTime * 7.0 + uv.x * 15.0) * 0.1;
    uv.x += glitchFactorX;
    uv.y += glitchFactorY;

    float glitchLine = fract(sin(dot(uv * uTime, vec2(12.9898, 78.233))) * 43758.5453);
    if (glitchLine < 0.1) {
        uv.x += sin(uTime * 50.0) * 0.02;
    } else if (glitchLine < 0.2) {
        uv.y += cos(uTime * 50.0) * 0.02;
    }

    float glitchBlock = fract(sin(dot(uv * uTime, vec2(39.3468, 11.135))) * 23454.2345);
    if (glitchBlock < 0.15) {
        uv.x = mod(uv.x * 5.0, 1.0);
        uv.y = mod(uv.y * 5.0, 1.0);
    }

    vec2 uvOffset = vec2(sin(uTime * 20.0 + uv.y * 30.0), cos(uTime * 20.0 + uv.x * 30.0)) * 0.03;
    uv += uvOffset;

    gl_FragColor = texture2D(uTex, uv);
}
