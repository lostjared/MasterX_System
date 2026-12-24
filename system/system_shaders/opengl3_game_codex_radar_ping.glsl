#version 130
// Radar ping: green sweep line and expanding detection rings.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    float r = length(p);
    float a = atan(p.y, p.x);
    float sweepA = uTime * 2.2;
    float sweep = 1.0 - smoothstep(0.0, 0.18, abs(atan(sin(a - sweepA), cos(a - sweepA))));
    float ring = smoothstep(0.015, 0.0, abs(r - mod(uTime * 0.22, 0.55)));
    vec3 c = texture2D(uTex, vUV).rgb * vec3(0.75, 1.0, 0.75);
    c += vec3(0.1, 1.0, 0.25) * (sweep * smoothstep(0.55, 0.02, r) + ring) * 0.65;
    gl_FragColor = vec4(c, 1.0);
}
