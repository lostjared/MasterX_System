#version 130
// Cool moody gl_FragColor grade for sci-fi / horror games.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = (c - 0.5) * 1.08 + 0.46;
    c *= vec3(0.88, 0.97, 1.08);
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    c = mix(vec3(lum) * vec3(0.9, 1.0, 1.1), c, 0.78);
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
