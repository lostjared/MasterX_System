#version 130
// Metal helix — twin spiral sheen lines around screen, faint.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float a = atan(p.y, p.x);
    float r = length(p);
    float h1 = sin(a * 2.0 + r * 18.0 - uTime * 0.5);
    float h2 = sin(a * 2.0 + r * 18.0 - uTime * 0.5 + 3.14159);
    float helix = max(smoothstep(0.85, 1.0, h1), smoothstep(0.85, 1.0, h2));
    gl_FragColor = vec4(c + vec3(0.85, 0.92, 1.10) * helix * 0.50, 1.0);
}
