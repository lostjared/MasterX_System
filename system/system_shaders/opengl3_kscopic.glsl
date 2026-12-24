#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float N = 8.0;
    vec2 center = vec2(0.5, 0.5);
    vec2 pos = vUV - center;
    float angle = atan(pos.y, pos.x);
    float radius = length(pos);
    float speed = uTime * 0.05;
    angle += speed;
    angle = mod(angle, 6.2831853 / N);
    angle = abs(angle - (3.14159265 / N));
    vec2 kaleidoscopicTC;
    kaleidoscopicTC.x = radius * cos(angle);
    kaleidoscopicTC.y = radius * sin(angle);
    kaleidoscopicTC += center;
    vec2 warpedCoords;
    warpedCoords.x = fract(kaleidoscopicTC.x + uTime * 1.0);
    warpedCoords.y = fract(kaleidoscopicTC.y + uTime * 1.0);
    gl_FragColor = texture2D(uTex, warpedCoords);
}
