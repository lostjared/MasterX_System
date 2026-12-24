#version 130
// Gem kaleido edges — kaleidoscope reflection ONLY at extreme edges.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 kaleido(vec2 uv, float seg) {
    vec2 p = uv - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float a = atan(p.y, p.x);
    float r = length(p);
    float st = 6.28318 / seg;
    a = mod(a, st); a = abs(a - st * 0.5);
    p = vec2(cos(a), sin(a)) * r;
    p.x /= uResolution.x / uResolution.y;
    return p + 0.5;
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float r = length(p);
    float edge = smoothstep(0.25, 0.65, r);
    vec2 kuv = kaleido(vUV, 6.0);
    vec3 k = texture2D(uTex, kuv).rgb;
    gl_FragColor = vec4(mix(c, k, edge * 0.85), 1.0);
}
