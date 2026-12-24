#version 130
// Aurora tunnel — soft northern-lights vignette around frame edges.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float r = length(p);
    float edge = smoothstep(0.20, 0.75, r);
    float wave = sin(atan(p.y, p.x) * 3.0 + uTime * 0.5) * 0.5 + 0.5;
    vec3 aurora = mix(vec3(0.10, 0.95, 0.55), vec3(0.55, 0.30, 1.05), wave);
    c = mix(c, c + aurora, edge * 0.55);
    gl_FragColor = vec4(c, 1.0);
}
