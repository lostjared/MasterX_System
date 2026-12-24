#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float len) {
    float m = mod(x, len * 2.0);
    return abs(m - len);
}

float rand(float n) {
    return fract(sin(n) * 43758.5453123);
}

void main(void) {
    vec2 center = vec2(0.5, 0.5);
    vec2 off = vUV - center;
    float maxR = length(vec2(0.5));
    float r = length(off);
    float nr = r / maxR;
    float ang = atan(off.y, off.x);

    float distortion = 0.5;
    float dr = nr + distortion * (nr * nr);
    dr = clamp(dr, 0.0, 1.0) * maxR;
    vec2 d = center + dr * vec2(cos(ang), sin(ang));

    float dir = sign(rand(floor(uTime * 0.2)) - 0.5);
    float phase = rand(floor(uTime * 0.1)) * 6.2831853;
    float rotateSpeed = 1.0;
    float warpSpeed = 0.1;

    ang += dir * (phase + uTime * rotateSpeed);

    vec2 dp = d - center;
    float ca = cos(ang), sa = sin(ang);
    vec2 rot = vec2(ca * dp.x - sa * dp.y, sa * dp.x + ca * dp.y) + center;

    float t = uTime * warpSpeed;
    vec2 w = vec2(pingPong(rot.x + t, 1.0), pingPong(rot.y + t, 1.0));

    gl_FragColor = texture2D(uTex, w);
}
