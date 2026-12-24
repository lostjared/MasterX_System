#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float PI = 3.1415926535897932384626433832795;

float pingPong(float x, float length) {
    float m = mod(x, length * 2.0);
    return m <= length ? m : length * 2.0 - m;
}

void main(void){
    float aspect = uResolution.x / uResolution.y;
    vec2 ar = vec2(aspect, 1.0);

    vec2 p = (vUV - 0.5) * ar;

    float base = 1.65;
    float period = log(base);
    float t = uTime * 0.45;
    float r = length(p) + 1e-6;
    float a = atan(p.y, p.x);

    float k = fract((log(r) - t) / period);
    float rw = exp(k * period);
    a += t * 0.4;

    vec2 z = vec2(cos(a), sin(a)) * rw;

    float swirl = sin(pingPong(uTime * PI,10.0) * 0.6 + r * 5.0) * 0.1;
    z += swirl * normalize(p);

    vec2 uv = z / ar + 0.5;
    uv = fract(uv);

    vec4 tex = texture2D(uTex, uv);
    gl_FragColor = tex;
}


