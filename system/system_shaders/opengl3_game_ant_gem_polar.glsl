#version 130
// Gem polar — slight polar-coordinate sheen rotating slowly (no warp).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float a = atan(p.y, p.x) + uTime * 0.3;
    float r = length(p);
    float spoke = sin(a * 5.0) * 0.5 + 0.5;
    float mask = smoothstep(0.7, 0.0, r);
    vec3 tint = mix(vec3(0.65, 0.40, 1.10), vec3(0.30, 0.95, 1.10), spoke);
    gl_FragColor = vec4(c + tint * mask * 0.40, 1.0);
}
