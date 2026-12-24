#version 130
// EMP blast: expanding shockwave ring with gl_FragColor invert inside the wave.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 v = vUV - 0.5;
    float r = length(v);
    float wave = mod(uTime * 0.6, 1.4);
    float ring = exp(-pow((r - wave) * 14.0, 2.0));
    vec2 dir = normalize(v + 1e-5);
    vec3 c = texture2D(uTex, vUV - dir * ring * 0.04).rgb;
    if (r < wave) {
        c = mix(c, 1.0 - c, smoothstep(0.0, 0.15, wave - r) * 0.6);
    }
    c += vec3(0.4, 0.7, 1.0) * ring;
    gl_FragColor = vec4(c, 1.0);
}
