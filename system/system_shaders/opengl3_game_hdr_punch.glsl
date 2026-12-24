#version 130
// HDR-style contrast and saturation lift. Makes dull SDR games pop.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 mapped = c / (c + vec3(0.18));
    mapped = mapped * 1.18;
    float lum = dot(mapped, vec3(0.299, 0.587, 0.114));
    mapped = mix(vec3(lum), mapped, 1.20);
    mapped = pow(clamp(mapped, 0.0, 1.0), vec3(0.93));
    gl_FragColor = vec4(mapped, 1.0);
}
