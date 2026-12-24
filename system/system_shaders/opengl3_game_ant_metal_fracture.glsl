#version 130
// Metal fracture — faint static crack overlay, mostly transparent.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * 6.0;
    vec2 g = floor(p), f = fract(p);
    float d = 1.0;
    for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
        vec2 o = vec2(i, j);
        vec2 r = o + vec2(hash(g + o), hash(g + o + 7.0)) - f;
        d = min(d, dot(r, r));
    }
    float crack = smoothstep(0.005, 0.0, d - 0.02) * 0.60;
    gl_FragColor = vec4(c - vec3(crack) * 0.7 + vec3(0.05, 0.10, 0.20) * crack, 1.0);
}
