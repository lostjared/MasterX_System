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
    vec2 p = (vUV - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float front = fract(uTime * 0.42);
    float shock = exp(-abs(fract(r * 1.35 - front + 0.5) - 0.5) * 26.0);
    float spiral = sin(r * 58.0 - a * 13.0 - uTime * 14.0);
    a += 1.35 / r + shock * 1.4 + uTime * 0.72;
    r += spiral * (0.025 + shock * 0.065);
    vec2 uv = fract(vec2(cos(a), sin(a)) * r / ar + 0.5);
    vec2 radial = vec2(cos(a), sin(a)) / ar;
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + radial * shock * 0.055));
    vec3 rgb = mix(c0.rgb, c1.bgr, shock * 0.58);
    rgb += vec3(0.12, 0.35, 0.8) * shock * 0.5;
    gl_FragColor = vec4(rgb, c0.a);
}
