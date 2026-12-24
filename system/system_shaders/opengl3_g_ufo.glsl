#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec2 rotate(vec2 pos, float angle) {
    float s = sin(angle);
    float c = cos(angle);
    pos -= vec2(0.5);
    pos = mat2(c, -s, s, c) * pos;
    pos += vec2(0.5);
    return pos;
}

void main(void) {
    vec2 pos = vUV;
    float aspectRatio = uResolution.x / uResolution.y;
    pos.x *= aspectRatio;

    float spinSpeed = uTime * 0.5;
    pos = rotate(pos, spinSpeed);
    float dist = distance(pos, vec2(0.5 * aspectRatio, 0.5));
    float scale = 1.0 + 0.2 * sin(dist * 15.0 - uTime * 2.0);
    pos = (pos - vec2(0.5)) * scale + vec2(0.5);
    gl_FragColor = texture2D(uTex, pos);
}

