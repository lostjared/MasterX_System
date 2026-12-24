#version 130
// Handheld-style LCD pixel grid. Adds dot-matrix character to retro/pixel games.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 cell = fract(gl_FragCoord.xy / 2.0);
    float gx = smoothstep(0.0, 0.15, cell.x) * (1.0 - smoothstep(0.85, 1.0, cell.x));
    float gy = smoothstep(0.0, 0.15, cell.y) * (1.0 - smoothstep(0.85, 1.0, cell.y));
    float grid = mix(0.78, 1.0, gx * gy);
    gl_FragColor = vec4(c * grid, 1.0);
}
