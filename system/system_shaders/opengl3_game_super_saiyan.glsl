#version 130
// Power-up aura: golden bloom on bright pixels, edge electricity.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 sum = vec3(0.0);
    for (int i = -2; i <= 2; ++i) {
        for (int j = -2; j <= 2; ++j) {
            sum += max(texture2D(uTex, vUV + vec2(i, j) * px * 2.0).rgb - 0.55, 0.0);
        }
    }
    sum /= 25.0;
    vec3 gold = sum * vec3(2.4, 1.9, 0.4);
    float flick = 0.85 + 0.15 * hash(floor(gl_FragCoord.xy * 0.1) + floor(uTime * 25.0));
    c += gold * flick;
    c.r += 0.05; c.g += 0.04;
    gl_FragColor = vec4(c, 1.0);
}
