#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 centeredCoord = (vUV * 2.0) - vec2(1.0, 1.0);
    float stretchFactor = 1.0 + (1.0 - abs(centeredCoord.y)) * 0.5;
    centeredCoord.x *= sin(stretchFactor * sin(uTime));
    vec2 stretchedCoord = (centeredCoord + vec2(1.0, 1.0)) / 2.0;
    gl_FragColor = texture2D(uTex, stretchedCoord);
}
