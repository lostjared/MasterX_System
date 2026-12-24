#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV - 0.5;
    float dist = length(uv);
    float ripple = sin(dist * 20.0 - uTime * 5.0);
    float angle = ripple + uTime * 2.0;
    float s = sin(angle);
    float c = cos(angle);
    vec2 offset = vec2(c, s) * ripple * 0.05;
    vec2 pattern = sin(fract(uv * 10.0 + offset) * uTime);
    float brightness = fract(pattern.x * pattern.y * 10.0);
    vec3 colorValue = vec3(0.5 + 0.5 * sin(10.0 * dist + uTime), 0.5 + 0.5 * cos(10.0 * dist + uTime), brightness);

    vec4 texColor = texture2D(uTex, uv + 0.5 + offset);
    gl_FragColor = vec4(colorValue, 1.0) * texColor;
}
