#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 center = vec2(0.5) + vec2(sin(uTime * 0.47), sin(uTime * 0.71)) * 0.1;
    vec2 p = (vUV - center) * ar;
    p.x *= 0.62 + 0.22 * sin(uTime * 0.8);
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float tide = sin(p.x * 36.0 + uTime * 7.0) + cos(p.y * 43.0 - uTime * 9.0);
    float surge = sin(r * 57.0 - uTime * 12.0 + tide * 1.8);
    a += 1.35 / r + uTime * 0.85 + tide * 0.16;
    r += surge * 0.055;
    vec2 q = vec2(cos(a), sin(a)) * r;
    q.x /= 0.62 + 0.22 * sin(uTime * 0.8);
    vec2 uv = fract(q / ar + center);
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + vec2(tide, surge) * 0.025));
    gl_FragColor = vec4(mix(c0.rgb, c1.gbr, 0.34) * (0.78 + abs(surge) * 0.35), c0.a);
}
