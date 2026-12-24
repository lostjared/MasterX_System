#version 130
// Metal prism — gentle RGB chromatic split on edges of bright objects.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float r = length(p);
    vec2 dir = p / max(r, 1e-4);
    float k = 0.0090 * smoothstep(0.0, 0.7, r);
    float rC = texture2D(uTex, vUV + dir * k).r;
    float gC = texture2D(uTex, vUV).g;
    float bC = texture2D(uTex, vUV - dir * k).b;
    gl_FragColor = vec4(rC, gC, bC, 1.0);
}
