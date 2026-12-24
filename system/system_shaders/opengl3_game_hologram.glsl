#version 130
// Hologram: cyan tint, horizontal scan slices, occasional band drift.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main(void) {
    float band = floor(vUV.y * 80.0);
    float drift = (hash(band + floor(uTime * 6.0)) - 0.5) * 0.02;
    vec2 uv = vUV + vec2(drift, 0.0);
    vec3 c = texture2D(uTex, uv).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 holo = mix(vec3(0.0, 0.4, 0.7), vec3(0.6, 1.0, 1.2), lum);
    float line = 0.85 + 0.15 * sin(vUV.y * uResolution.y * 1.6 + uTime * 3.0);
    holo *= line;
    float flicker = 0.92 + 0.08 * hash(floor(uTime * 10.0));
    gl_FragColor = vec4(holo * flicker, 1.0);
}
