#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    float len = length(uv);
    float bubble = smoothstep(0.8, 1.0, 1.0 - len);
    vec2 distort = uv * (1.0 + 0.1 * sin(uTime + len * 20.0));
    vec4 texColor = texture2D(uTex, distort * 0.5 + 0.5);
    gl_FragColor = mix(texColor, vec4(1.0, 1.0, 1.0, 1.0), bubble);
}
