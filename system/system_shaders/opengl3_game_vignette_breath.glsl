#version 130
// Slowly breathing vignette - emphasizes screen center, very gentle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 v = vUV - 0.5;
    float r = dot(v, v);
    float breath = 1.05 + 0.10 * sin(uTime * 0.6);
    float vig = smoothstep(0.85, 0.10, r * breath);
    c *= mix(0.55, 1.0, vig);
    gl_FragColor = vec4(c, 1.0);
}
