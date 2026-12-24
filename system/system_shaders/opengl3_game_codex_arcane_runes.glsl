#version 130
// Arcane runes: rotating sigils over the screen for spell-cast feedback.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    float r = length(p);
    float a = atan(p.y, p.x);
    float sigil = step(0.93, sin(a * 12.0 - uTime * 2.4) * 0.5 + 0.5);
    sigil *= smoothstep(0.015, 0.0, abs(r - 0.32));
    float inner = smoothstep(0.01, 0.0, abs(fract((a + uTime) * 2.0) - 0.5) - 0.47) * smoothstep(0.28, 0.05, r);
    vec3 c = texture2D(uTex, vUV).rgb;
    c += vec3(0.75, 0.22, 1.0) * min(1.0, sigil + inner) * 0.85;
    gl_FragColor = vec4(c, 1.0);
}
