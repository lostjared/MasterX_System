#version 130
// Hollywood teal-and-orange grade with mild contrast lift.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = (c - 0.5) * 1.12 + 0.5;
    vec3 shadows = mix(c, c * vec3(0.85, 1.00, 1.15), smoothstep(0.4, 0.0, dot(c, vec3(0.333))));
    vec3 highs   = mix(shadows, shadows * vec3(1.18, 1.05, 0.85), smoothstep(0.5, 1.0, dot(c, vec3(0.333))));
    gl_FragColor = vec4(clamp(highs, 0.0, 1.0), 1.0);
}
