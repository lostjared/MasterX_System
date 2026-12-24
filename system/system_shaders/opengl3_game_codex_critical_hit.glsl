#version 130
// Critical hit: white flash, red shards, and impact ripple.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float r = length(p);
    float beat = pow(0.5 + 0.5 * sin(uTime * 10.0), 8.0);
    float shards = step(0.92, sin(atan(p.y, p.x) * 18.0 + r * 25.0 - uTime * 8.0) * 0.5 + 0.5);
    float ripple = exp(-pow((r - 0.22 - beat * 0.25) * 18.0, 2.0));
    vec3 c = texture2D(uTex, clamp(vUV - normalize(p + 1e-5) * ripple * 0.03, 0.0, 1.0)).rgb;
    c = mix(c, vec3(1.0), beat * 0.35);
    c += vec3(1.0, 0.05, 0.02) * shards * ripple * 0.9;
    gl_FragColor = vec4(c, 1.0);
}
