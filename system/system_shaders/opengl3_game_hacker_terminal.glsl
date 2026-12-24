#version 130
// Hacker terminal: green phosphor monochrome, scanlines, occasional flicker.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    lum = pow(lum, 0.85);
    vec3 green = vec3(0.05, 1.0, 0.25) * lum;
    float scan = 0.85 + 0.15 * sin(vUV.y * uResolution.y * 3.14159);
    float flick = 0.95 + 0.05 * hash(floor(uTime * 18.0));
    green *= scan * flick;
    float vig = smoothstep(0.95, 0.4, length(vUV - 0.5));
    gl_FragColor = vec4(green * vig, 1.0);
}
