#version 130
// Soft 4x downsample mosaic for chunky-pixel retro look.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 4.0 / uResolution;
    vec2 snap = (floor(vUV / px) + 0.5) * px;
    vec3 c = texture2D(uTex, snap).rgb;
    gl_FragColor = vec4(c, 1.0);
}
