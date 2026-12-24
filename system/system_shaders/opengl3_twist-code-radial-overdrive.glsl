#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (vUV - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float w0 = sin(r * 34.0 - uTime * 7.0);
    float w1 = sin(r * 71.0 + a * 7.0 - uTime * 13.0);
    float w2 = cos(r * 143.0 - a * 11.0 + uTime * 19.0);
    float wave = w0 * 0.06 + w1 * 0.035 + w2 * 0.017;
    a += 1.0 / r + uTime * 1.15 + w1 * 0.22;
    r += wave;
    vec2 uv = fract(vec2(cos(a), sin(a)) * r / ar + 0.5);
    vec2 kick = vec2(cos(a), sin(a)) / ar * wave;
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + kick * 1.8));
    vec3 rgb = mix(c0.rgb, c1.rgb, 0.52);
    rgb *= 0.68 + 0.22 * w0 + 0.22 * w1 + 0.18 * w2 + 0.55;
    gl_FragColor = vec4(rgb, c0.a);
}
