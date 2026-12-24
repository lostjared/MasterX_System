#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec4 texColor = texture2D(uTex, vUV);
    gl_FragColor = vec4(1.0 - texColor.rgb, texColor.a);
}
