#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
    float time = uTime * 0.5;
    float time_t = mod(uTime, 15.0);
    float angle = time;
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 toCenter = uv - center;
    float radius = length(toCenter);
    float theta = atan(toCenter.y, toCenter.x) + time;
    float pattern = abs(sin(12.0 * theta) * cos(12.0 * radius));
    vec3 colorShift = vec3(0.5 * sin(time) + 0.5, 0.5 * cos(time) + 0.5, sin(radius - time));
    vec3 finalColor = (0.2 + 0.8 * pattern) + colorShift * pattern;
    vec4 text_color = texture2D(uTex, vUV);
    vec4 fc = vec4(finalColor, 1.0);
    gl_FragColor = sin(mix(text_color, fc, 0.3) * length(time_t));
    gl_FragColor.a = 1.0;
}
