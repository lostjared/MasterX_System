#version 130
// Sepia + soft brown tint for old-timey feel.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 sep = vec3(lum) * vec3(1.05, 0.85, 0.65);
    sep = mix(c, sep, 0.85);
    vec2 v = vUV - 0.5;
    sep *= mix(0.7, 1.0, smoothstep(0.6, 0.05, dot(v, v)));
    gl_FragColor = vec4(sep, 1.0);
}
