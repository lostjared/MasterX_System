#version 130
// Anime-style radial speed lines from screen center.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 v = vUV - 0.5;
    float a = atan(v.y, v.x);
    float r = length(v);
    float spokes = 64.0;
    float idx = floor(a / (6.2831853 / spokes));
    float seed = hash(idx);
    float band = step(0.5, fract(seed * 7.0 + uTime * (0.5 + seed)));
    float reach = smoothstep(0.18, 0.55, r) * band;
    vec3 line = mix(c, vec3(1.0), reach * 0.85);
    gl_FragColor = vec4(line, 1.0);
}
