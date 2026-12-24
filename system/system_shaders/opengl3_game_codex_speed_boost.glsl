#version 130
// Speed boost: directional streaks and bright center tunnel.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    vec2 dir = normalize(p + 1e-5);
    vec3 acc = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < 8; ++i) {
        float f = float(i);
        float w = exp(-f * 0.32);
        acc += texture2D(uTex, clamp(vUV - dir * f * 0.012, 0.0, 1.0)).rgb * w;
        total += w;
    }
    float streak = pow(1.0 - abs(sin(atan(p.y, p.x) * 18.0 + uTime * 8.0)), 9.0);
    vec3 c = acc / total + vec3(0.25, 0.55, 1.0) * streak * length(p);
    gl_FragColor = vec4(c, 1.0);
}
