#version 130
// Freeze: blue tint, reduced saturation, faceted ice tessellation distortion.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 hash2(vec2 p) {
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return fract(sin(p) * 43758.5453) - 0.5;
}

void main(void) {
    vec2 g = floor(vUV * 18.0);
    vec2 f = fract(vUV * 18.0);
    vec2 jitter = hash2(g) * 0.3;
    vec2 facet = (f - 0.5 + jitter) * 0.012;
    vec3 c = texture2D(uTex, vUV + facet).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 ice = mix(vec3(0.55, 0.75, 1.0), vec3(0.95, 1.0, 1.05), lum);
    c = mix(c, ice, 0.55);
    float sparkle = step(0.985, fract(sin(dot(g, vec2(12.9, 78.2))) * 43758.0 + uTime));
    c += vec3(sparkle);
    gl_FragColor = vec4(c, 1.0);
}
