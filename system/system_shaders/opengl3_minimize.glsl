#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float ripple(vec2 pos, float time, float speed, float frequency) {
    float aspectRatio = uResolution.x / uResolution.y;
    pos.x *= aspectRatio;
    float d = distance(pos, vec2(0.5 * aspectRatio, 0.5));
    return sin(d * frequency - time * speed) * exp(-d * 3.0);
}

void main(void) {
    vec2 pos = vUV;
    float time_t = mod(uTime, 3.5);
    float x = ripple(pos, uTime, 0.5, 12.0);
    pos = (pos * x) + (pos * time_t);
    gl_FragColor = texture2D(uTex, pos);
}

