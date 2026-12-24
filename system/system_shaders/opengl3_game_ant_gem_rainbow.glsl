#version 130
// Gem rainbow — gentle rainbow saturation boost based on hue, very mild.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 sat = mix(vec3(lum), c, 1.45);
    float h = lum + uTime * 0.05;
    vec3 rainbow = 0.5 + 0.5 * cos(6.28318 * (h + vec3(0.0, 0.33, 0.67)));
    gl_FragColor = vec4(mix(sat, sat * (0.65 + 0.85 * rainbow), 0.70), 1.0);
}
