#version 130
// Liquid mirror — soft horizontal sheen band scrolls down the frame.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float band = fract(vUV.y - uTime * 0.08);
    float sheen = smoothstep(0.42, 0.50, band) * smoothstep(0.58, 0.50, band);
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 mir = mix(c, c * 0.85 + vec3(lum) * 0.45, 0.55);
    gl_FragColor = vec4(mir + sheen * vec3(0.85, 0.92, 1.0) * 0.85, 1.0);
}
