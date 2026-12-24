#version 130
// Metal glacier — icy blue tint with subtle frost speckle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 glacier = c * vec3(0.78, 0.95, 1.20) + vec3(0.04, 0.08, 0.16);
    float n = hash(floor(vUV * uResolution / 2.0));
    float frost = step(0.94, n) * 0.50;
    gl_FragColor = vec4(glacier + vec3(0.8, 0.95, 1.0) * frost, 1.0);
}
