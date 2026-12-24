#version 130
// Stealth cloak: glassy displacement with desaturated shimmer.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float wave = sin(p.y * 70.0 + uTime * 5.0) * sin(p.x * 43.0 - uTime * 3.0);
    vec2 uv = vUV + vec2(wave * 0.012, cos(p.x * 55.0 + uTime * 4.0) * 0.006);
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float veil = smoothstep(0.65, 0.05, dot(p, p));
    c = mix(c, vec3(lum) * vec3(0.65, 0.9, 1.0), veil * 0.55);
    c += vec3(0.15, 0.5, 0.8) * abs(wave) * veil;
    gl_FragColor = vec4(c, 1.0);
}
