#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 center = vec2(0.5) + vec2(sin(uTime * 0.73), cos(uTime * 0.91)) * 0.11;
    vec2 p = (vUV - center) * ar;
    p += vec2(sin(p.y * 9.0 + uTime * 2.7), cos(p.x * 8.0 - uTime * 2.2)) * 0.055;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float coil = sin(-log(r) * 15.0 + a * 6.0 - uTime * 9.0);
    a += 1.05 / r + coil * 0.3 + uTime * 0.8;
    vec2 uv = vec2(fract(a / TAU * 3.0 - log(r) * 0.7),
                   fract(-log(r) * 0.9 + coil * 0.1 + uTime * 0.55));
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + vec2(coil, -coil) * 0.055));
    float scales = pow(abs(coil), 2.0);
    gl_FragColor = vec4(mix(c0.rgb, c1.gbr, 0.25 + scales * 0.35) * (0.7 + scales * 0.5), c0.a);
}
