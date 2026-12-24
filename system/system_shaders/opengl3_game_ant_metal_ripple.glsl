#version 130
// Metal ripple — concentric ripple sheen from center, very subtle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float r = length(p);
    float ring = sin(r * 38.0 - uTime * 1.2) * 0.5 + 0.5;
    ring = smoothstep(0.65, 1.0, ring) * smoothstep(0.7, 0.05, r) * 0.45;
    gl_FragColor = vec4(c + vec3(0.95, 0.97, 1.10) * ring, 1.0);
}
