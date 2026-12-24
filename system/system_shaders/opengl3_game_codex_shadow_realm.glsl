#version 130
// Shadow realm: dark desaturated phase with violet highlights.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float wave = sin((p.x * p.y) * 120.0 + uTime * 2.0) * 0.008;
    vec3 c = texture2D(uTex, clamp(vUV + vec2(wave, -wave), 0.0, 1.0)).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float pulse = 0.5 + 0.5 * sin(uTime * 1.5);
    c = mix(c, vec3(lum) * vec3(0.55, 0.45, 0.8), 0.75);
    c *= 0.55 + 0.25 * pulse;
    c += vec3(0.18, 0.0, 0.35) * smoothstep(0.05, 0.35, dot(p, p));
    gl_FragColor = vec4(c, 1.0);
}
