#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 whirl(vec2 uv, vec2 center, float direction) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (uv - center) * ar;
    float r = length(p) + 0.025;
    float a = atan(p.y, p.x);
    a += direction * (1.0 / r + uTime * 1.25);
    r += sin(r * 48.0 - uTime * 9.0 + direction * a * 6.0) * 0.045;
    return vec2(cos(a), sin(a)) * r / ar + center;
}

void main(void) {
    vec2 orbit = vec2(cos(uTime * 0.7), sin(uTime * 0.7)) * 0.17;
    vec2 u0 = whirl(vUV, vec2(0.5) + orbit, 1.0);
    vec2 u1 = whirl(vUV, vec2(0.5) - orbit, -1.0);
    vec2 uv = fract(mix(u0, u1, 0.5 + 0.5 * sin((vUV.x + vUV.y) * 35.0 - uTime * 6.0)));
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(mix(u1, u0, 0.36)));
    float braid = 0.5 + 0.5 * sin((vUV.x - vUV.y) * 50.0 + uTime * 8.0);
    gl_FragColor = vec4(mix(c0.rgb, c1.bgr, braid * 0.42), c0.a);
}
