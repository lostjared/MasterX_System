#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 vortexUV(vec2 tc0, float turn, float radialShift) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (tc0 - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float wave = sin(r * 46.0 - uTime * 10.0 + a * 5.0);
    a += uTime * 1.1 + turn / r + wave * 0.28;
    r += radialShift + wave * 0.04;
    return fract(vec2(cos(a), sin(a)) * r / ar + 0.5);
}

void main(void) {
    vec2 ur = vortexUV(vUV, 1.22, 0.012);
    vec2 ug = vortexUV(vUV, 1.05, 0.0);
    vec2 ub = vortexUV(vUV, 0.88, -0.012);
    vec3 rgb = vec3(texture2D(uTex, ur).r,
                    texture2D(uTex, ug).g,
                    texture2D(uTex, ub).b);
    float r = length(vUV - 0.5);
    rgb *= 0.85 + 0.35 * sin(r * 70.0 - uTime * 9.0);
    gl_FragColor = vec4(rgb, texture2D(uTex, ug).a);
}
