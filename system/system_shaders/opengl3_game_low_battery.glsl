#version 130
// Low-battery handheld: dim, slight green-yellow shift, occasional flicker.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float t = floor(uTime * 12.0);
    float flicker = 0.85 + 0.15 * hash(t);
    if (hash(t * 0.3) > 0.96) flicker *= 0.4;
    c *= flicker;
    c *= vec3(0.95, 1.0, 0.78);
    float vig = smoothstep(1.0, 0.5, length(vUV - 0.5));
    gl_FragColor = vec4(c * vig * 0.85, 1.0);
}
