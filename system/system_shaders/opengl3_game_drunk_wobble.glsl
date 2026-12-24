#version 130
// Slow gentle wobble. Useful for drunk/dazed status effects.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    uv.x += sin(uTime * 1.7 + uv.y * 6.0) * 0.006;
    uv.y += cos(uTime * 1.3 + uv.x * 5.0) * 0.006;
    vec3 c = texture2D(uTex, uv).rgb;
    gl_FragColor = vec4(c, 1.0);
}
