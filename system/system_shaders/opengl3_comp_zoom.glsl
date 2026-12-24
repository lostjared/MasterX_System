#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 compositeEffect(vec2 uv) {
    float offset = 0.01;
    vec3 col;
    col.r = texture2D(uTex, uv + vec2(offset, 0.0)).r;
    col.g = texture2D(uTex, uv).g;
    col.b = texture2D(uTex, uv - vec2(offset, 0.0)).b;
    float noise = fract(sin(dot(uv.xy, vec2(12.9898, 78.233))) * 43758.5453);
    col += noise * 0.05;
    float scanline = sin(uv.y * uResolution.y * 1.5) * 0.1;
    col -= scanline;
    float bleed = sin(uv.y * uResolution.y * 0.2 + uTime * 5.0) * 0.005;
    col.r += bleed * 0.002;
    col.b -= bleed * 0.002;
    return col;
}

void main(void) {
    vec2 ar = vec2(uResolution.x / uResolution.y, 1.0);
    vec2 c = vec2(0.5);
    float amp = 0.2;
    float speed = 0.8;
    float zoom = 1.0 + amp * sin(uTime * speed);
    vec2 p = (vUV - c) * ar;
    p /= zoom;
    vec2 uv = p / ar + c;
    uv = clamp(uv, 0.0, 1.0);
    vec3 col = compositeEffect(uv);
    gl_FragColor = vec4(col, 1.0);
}
