#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 mirrorTile(vec2 uv) {
    return 1.0 - abs(fract(uv * 0.5) * 2.0 - 1.0);
}

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (vUV - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float lattice = sin(a * 16.0 + r * 42.0 - uTime * 8.0);
    a += 1.35 / r + uTime * 0.85 + lattice * 0.2;
    float rr = fract(-log(r) * 0.45 + uTime * 0.37) * (0.45 + r);
    vec2 q = vec2(cos(a), sin(a)) * rr / ar + 0.5;
    vec2 uv = mirrorTile(q * (3.0 + 0.7 * sin(uTime * 0.6)));
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, mirrorTile(uv.yx * 1.7 + lattice * 0.08));
    float mirrorPulse = 0.5 + 0.5 * cos(a * 8.0 - uTime * 6.0);
    gl_FragColor = vec4(mix(c0.rgb, c1.bgr, 0.2 + mirrorPulse * 0.45), c0.a);
}
