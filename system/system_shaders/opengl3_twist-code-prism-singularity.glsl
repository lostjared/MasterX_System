#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec2 prismWarp(vec2 uv, float phase) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (uv - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float shard = sin(a * 21.0 + r * 63.0 - uTime * 12.0 + phase);
    a += 1.18 / r + uTime * 0.9 + shard * 0.23 + phase;
    r += shard * 0.038 + phase * 0.006;
    return fract(vec2(cos(a), sin(a)) * r / ar + 0.5);
}

void main(void) {
    vec2 ur = prismWarp(vUV, 0.18);
    vec2 ug = prismWarp(vUV, 0.0);
    vec2 ub = prismWarp(vUV, -0.18);
    vec3 rgb = vec3(texture2D(uTex, ur).r,
                    texture2D(uTex, ug).g,
                    texture2D(uTex, ub).b);
    vec3 crossed = texture2D(uTex, fract(ug.yx * 1.25)).bgr;
    float flare = pow(abs(sin(length(vUV - 0.5) * 90.0 - uTime * 15.0)), 7.0);
    rgb = mix(rgb, crossed, flare * 0.3) + flare * vec3(0.18, 0.06, 0.25);
    gl_FragColor = vec4(rgb, texture2D(uTex, ug).a);
}
