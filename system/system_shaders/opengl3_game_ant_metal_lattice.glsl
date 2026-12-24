#version 130
// Metal lattice — faint moving grid lattice overlay.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * uResolution / 24.0 + vec2(uTime * 0.05, 0.0);
    vec2 g = abs(fract(p) - 0.5);
    float line = min(g.x, g.y);
    float lattice = smoothstep(0.08, 0.0, line) * 0.45;
    gl_FragColor = vec4(c + vec3(0.4, 0.75, 1.05) * lattice, 1.0);
}
