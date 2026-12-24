#version 130
// NES-style 64-gl_FragColor palette quantization.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = floor(c * 4.0 + 0.5) / 4.0;
    c = pow(c, vec3(0.95));
    gl_FragColor = vec4(c, 1.0);
}
