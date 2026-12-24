#version 130
// Frac cosine — gentle cosine-palette tint based on luminance.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float t = lum + uTime * 0.05;
    vec3 pal = 0.5 + 0.5 * cos(6.28318 * t + vec3(0.0, 0.45, 0.95));
    gl_FragColor = vec4(mix(c, c * pal * 1.8, 0.55), 1.0);
}
