#version 130
// Toxic / radiation green wash with subtle vignette pulse.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    c = mix(c, vec3(lum) * vec3(0.55, 1.00, 0.55), 0.45);
    vec2 v = vUV - 0.5;
    float pulse = 0.5 + 0.5 * sin(uTime * 1.5);
    c *= mix(0.7, 1.0, smoothstep(0.55, 0.05, dot(v, v) * (1.0 + 0.15 * pulse)));
    gl_FragColor = vec4(c, 1.0);
}
