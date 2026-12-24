#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float x = uv.x + sin(uv.y * 10.0 + uTime * 5.0) * 0.05;
    float y = uv.y + cos(uv.x * 10.0 + uTime * 5.0) * 0.05;
    vec2 displacedUV = vec2(x, y);
    vec4 texColor = texture2D(uTex, displacedUV);
    float haze = sin(uv.y * 20.0 + uTime * 10.0) * 0.5 + 0.5;
    vec4 hazeColor = vec4(0.8, 0.3, 1.0, 1.0) * haze;
    gl_FragColor = texColor + hazeColor;
}
