#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

vec2 spin(vec2 p, float a) {
    float c = cos(a), s = sin(a);
    return mat2(c, -s, s, c) * p;
}

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 scale = vec2(aspect, 1.0);
    vec2 p = (vUV - 0.5) * scale;
    float r = length(p);
    float a = atan(p.y, p.x);

    float rings = sin(r * 54.0 - uTime * 9.0 + sin(a * 6.0) * 2.5);
    float abyss = 1.0 / (r + 0.045);
    a += uTime * 1.15 + abyss * 1.35 + rings * 0.24;
    float rr = r + rings * 0.055 + sin(a * 11.0 - uTime * 5.0) * 0.025;
    vec2 q = spin(vec2(cos(a), sin(a)) * rr, -uTime * 0.3);
    vec2 uv = fract(q / scale * (1.0 + abyss * 0.055) + 0.5);

    vec2 tangent = vec2(-sin(a), cos(a)) / scale;
    float split = 0.003 + 0.009 * (1.0 - smoothstep(0.05, 0.75, r));
    vec3 col = vec3(texture2D(uTex, fract(uv + tangent * split)).r,
                    texture2D(uTex, uv).g,
                    texture2D(uTex, fract(uv - tangent * split)).b);
    float pulse = 0.78 + 0.32 * sin(r * 72.0 - uTime * 12.0);
    gl_FragColor = vec4(col * pulse, texture2D(uTex, uv).a);
}
