#version 130
// Cyberpunk grade: magenta shadows, cyan highlights, subtle bloom.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c  = texture2D(uTex, vUV).rgb;
    vec3 b  = texture2D(uTex, vUV + px * 2.0).rgb;
    vec3 d  = texture2D(uTex, vUV - px * 2.0).rgb;
    vec3 bloom = max(c, max(b, d)) - 0.6;
    bloom = max(bloom, 0.0);
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 shadow = vec3(0.45, 0.05, 0.55);
    vec3 highlight = vec3(0.10, 0.85, 0.95);
    vec3 graded = mix(shadow, highlight, smoothstep(0.0, 1.0, lum));
    c = mix(c, graded, 0.45) + bloom * vec3(1.2, 0.6, 1.4);
    gl_FragColor = vec4(c, 1.0);
}
