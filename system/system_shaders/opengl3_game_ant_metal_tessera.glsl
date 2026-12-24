#version 130
// Metal tessera — gentle mosaic tile borders.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * uResolution / 32.0;
    vec2 g = abs(fract(p) - 0.5);
    float edge = smoothstep(0.40, 0.50, max(g.x, g.y));
    gl_FragColor = vec4(mix(c, c * 0.55, edge * 0.85), 1.0);
}
