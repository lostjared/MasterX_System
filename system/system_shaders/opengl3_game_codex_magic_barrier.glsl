#version 130
// Magic barrier: circular runes and teal refraction.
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
    float glyphs = step(0.86, sin(a * 24.0 + uTime * 2.0) * 0.5 + 0.5);
    float rings = smoothstep(0.018, 0.0, abs(fract(r * 8.0 - uTime * 0.25) - 0.5) - 0.46);
    float mask = glyphs * rings * smoothstep(0.58, 0.18, r);
    vec2 uv = vUV + normalize(p + 1e-5) * mask * 0.035;
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    c += vec3(0.0, 0.9, 0.75) * mask;
    gl_FragColor = vec4(c, 1.0);
}
