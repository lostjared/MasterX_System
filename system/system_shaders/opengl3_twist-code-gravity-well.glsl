#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 center = vec2(0.5) + vec2(cos(uTime * 0.41), sin(uTime * 0.53)) * 0.06;
    vec2 p = (vUV - center) * ar;
    float r = length(p) + 0.002;
    float a = atan(p.y, p.x);
    float gravity = exp(-r * 2.1) / r;
    float wave = sin(r * 68.0 - uTime * 12.0 + gravity);
    a += gravity * 1.25 + uTime * 0.55;
    float rr = r * (0.76 + 0.2 * sin(uTime * 1.3)) + gravity * 0.025 + wave * 0.045;
    vec2 uv = fract(vec2(cos(a), sin(a)) * rr / ar + center);

    vec2 tangent = vec2(-sin(a), cos(a)) / ar;
    vec4 base = texture2D(uTex, uv);
    vec3 lens = vec3(texture2D(uTex, fract(uv + tangent * gravity * 0.004)).r,
                     base.g,
                     texture2D(uTex, fract(uv - tangent * gravity * 0.004)).b);
    float ring = exp(-abs(r - 0.29) * 18.0) * (0.5 + 0.5 * wave);
    gl_FragColor = vec4(lens * (0.72 + ring * 0.75), base.a);
}
