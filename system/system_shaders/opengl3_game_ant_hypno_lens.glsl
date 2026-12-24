#version 130
// Hypno lens — very mild radial barrel + brightness ring (gameplay-safe).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float r = length(p);
    float k = 1.0 + 0.14 * r * r;
    vec2 uv = p / k + 0.5;
    vec3 c = texture2D(uTex, uv).rgb;
    float ring = sin(r * 22.0 - uTime * 0.8) * 0.5 + 0.5;
    ring = smoothstep(0.65, 1.0, ring) * smoothstep(0.6, 0.1, r);
    c += vec3(0.7, 0.55, 1.10) * ring * 0.45;
    gl_FragColor = vec4(c, 1.0);
}
