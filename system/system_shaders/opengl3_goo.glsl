#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv *= uResolution.x / uResolution.y;
    float r = length(uv);
    float theta = atan(uv.y, uv.x);
    float spiralEffect = uTime * 0.2;
    r -= mod(spiralEffect, 4.0);
    theta += spiralEffect;
    vec2 distorted_uv = vec2(cos(theta), sin(theta)) * r;
    distorted_uv = (distorted_uv / (uResolution.x / uResolution.y)) * 0.5 + 0.5;

    vec4 texColor = texture2D(uTex, distorted_uv);
    gl_FragColor = vec4(texColor.rgb, 1.0);
}
