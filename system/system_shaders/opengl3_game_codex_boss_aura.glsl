#version 130
// Boss aura: hostile purple vignette and rotating radial pressure waves.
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
    float rays = pow(0.5 + 0.5 * sin(a * 9.0 + r * 18.0 - uTime * 3.0), 5.0);
    float edge = smoothstep(0.12, 0.58, r);
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 aura = vec3(0.7, 0.05, 1.0) * (edge * 0.55 + rays * 0.28);
    c = mix(c, c * vec3(0.85, 0.65, 1.05), edge * 0.45) + aura;
    gl_FragColor = vec4(c, 1.0);
}
