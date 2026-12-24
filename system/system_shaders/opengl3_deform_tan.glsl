#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 normCoord = vUV;
    float warpAmount = tan(uTime);
    vec2 warp = vec2(
        sin(normCoord.y * 10.0 + uTime) * warpAmount,
        cos(normCoord.x * 10.0 + uTime) * warpAmount
    );
    vec2 warpedCoord = normCoord + warp;
    gl_FragColor = texture2D(uTex, warpedCoord);
}
