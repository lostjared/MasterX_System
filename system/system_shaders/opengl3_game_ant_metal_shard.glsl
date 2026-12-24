#version 130
// Metal shard — angular triangular shard highlights, static, faint.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * 8.0;
    vec2 g = floor(p), f = fract(p);
    float tri = step(f.x + f.y, 1.0);
    float h = hash(g + tri);
    float sh = (0.5 + 0.5 * sin(uTime * 0.8 + h * 6.0)) * step(0.55, h) * 0.40;
    gl_FragColor = vec4(c + vec3(0.85, 0.95, 1.10) * sh, 1.0);
}
