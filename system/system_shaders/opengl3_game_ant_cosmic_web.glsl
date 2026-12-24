#version 130
// Cosmic web — faint procedural starfield filament pattern.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 g = floor(vUV * uResolution / 4.0);
    float h = hash(g);
    float twinkle = step(0.975, h) * (0.5 + 0.5 * sin(uTime * 2.0 + h * 30.0));
    vec2 p = vUV - 0.5;
    float web = sin(p.x * 18.0) * sin(p.y * 18.0);
    web = smoothstep(0.70, 1.0, web) * 0.30;
    c += vec3(0.7, 0.8, 1.0) * (twinkle * 1.0 + web);
    gl_FragColor = vec4(c, 1.0);
}
