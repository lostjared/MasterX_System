#version 130
// Disco floor: animated colored tile overlay, multiplied with the source.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

vec3 hue(float h) {
    return clamp(abs(mod(h * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
}

void main(void) {
    vec3 src = texture2D(uTex, vUV).rgb;
    vec2 cell = floor(vUV * vec2(16.0, 9.0));
    float seed = hash(cell);
    float beat = step(0.5, fract(uTime * 1.5 + seed));
    vec3 tile = hue(seed + uTime * 0.2);
    vec3 mixed = src * mix(vec3(0.7), tile * 1.6, beat * 0.7);
    gl_FragColor = vec4(mixed, 1.0);
}
