#version 130
// Nebula fold — folded gl_FragColor washes drifting across, gentle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    p = abs(p);
    float n = sin(p.x * 6.0 + p.y * 4.0 + uTime * 0.25);
    n = n * 0.5 + 0.5;
    vec3 neb = mix(vec3(0.20, 0.55, 1.10), vec3(1.05, 0.30, 0.70), n);
    gl_FragColor = vec4(c + neb * 0.40, 1.0);
}
