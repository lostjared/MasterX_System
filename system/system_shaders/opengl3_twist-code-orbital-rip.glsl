#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 orbitWarp(vec2 uv, vec2 c, float direction) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (uv - c) * ar;
    float r = length(p) + 0.018;
    float a = atan(p.y, p.x) + direction * (0.55 / r + uTime * 0.9);
    r += sin(r * 55.0 - uTime * 10.0 + direction * a * 8.0) * 0.036;
    return vec2(cos(a), sin(a)) * r / ar + c;
}

void main(void) {
    float t = uTime * 0.62;
    vec2 c0 = vec2(0.5) + vec2(cos(t), sin(t)) * 0.23;
    vec2 c1 = vec2(0.5) + vec2(cos(t + 2.094), sin(t + 2.094)) * 0.23;
    vec2 c2 = vec2(0.5) + vec2(cos(t + 4.189), sin(t + 4.189)) * 0.23;
    vec2 uv = orbitWarp(vUV, c0, 1.0);
    uv = orbitWarp(uv, c1, -1.0);
    uv = fract(orbitWarp(uv, c2, 1.0));
    vec4 tex = texture2D(uTex, uv);
    vec3 echo = texture2D(uTex, fract(uv.yx + vec2(0.07, -0.04))).bgr;
    gl_FragColor = vec4(mix(tex.rgb, echo, 0.28), tex.a);
}
