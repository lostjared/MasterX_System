#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
    float time = uTime * 0.5;
    float angle = time;
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 toCenter = uv - center;
    float radius = length(toCenter);
    float theta = atan(toCenter.y, toCenter.x) + time;
    float pattern = abs(sin(12.0 * theta) * cos(12.0 * radius));
    vec4 texColor = texture2D(uTex, vUV);
    vec2 modUv = vUV + (0.1 * pattern) * vec2(cos(theta), sin(theta));
    vec4 modTexColor = texture2D(uTex, modUv);
    gl_FragColor = mix(texColor, modTexColor, pattern);
}
