#version 130
// GBA LCD-style gl_FragColor compression: slightly washed, gamma-lifted, mild blue cast.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    mat3 m = mat3(0.80, 0.10, 0.10,
                  0.10, 0.82, 0.08,
                  0.12, 0.12, 0.82);
    c = m * c;
    c = pow(c, vec3(1.0 / 1.45));
    c = mix(c, c * vec3(0.96, 0.99, 1.04), 0.5);
    gl_FragColor = vec4(c, 1.0);
}
