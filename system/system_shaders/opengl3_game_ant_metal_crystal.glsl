#version 130
// Metal crystal — faint angular hex highlights overlay, time-shimmer.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hex(vec2 p) {
    p = abs(p);
    return max(p.x * 0.866 + p.y * 0.5, p.y);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = (vUV - 0.5);
    p.x *= uResolution.x / uResolution.y;
    p *= 12.0;
    vec2 g = floor(p);
    vec2 f = fract(p) - 0.5;
    float h = hex(f);
    float shim = smoothstep(0.40, 0.50, h) * (0.5 + 0.5 * sin(uTime + g.x + g.y));
    gl_FragColor = vec4(c + vec3(0.5, 0.75, 1.10) * shim * 0.40, 1.0);
}
