#version 130
// Rage mode: zoom punch-in, red overlay, RGB split, vignette.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 v = vUV - 0.5;
    float zoom = 0.92 + 0.02 * sin(uTime * 8.0);
    v *= zoom;
    vec2 uv = v + 0.5;
    float k = length(v) * 0.04;
    vec2 dir = normalize(v + 1e-5);
    float r = texture2D(uTex, uv + dir * k).r;
    float g = texture2D(uTex, uv).g;
    float b = texture2D(uTex, uv - dir * k).b;
    vec3 c = vec3(r, g, b);
    c.r = min(c.r * 1.25 + 0.1, 1.4);
    c.g *= 0.85;
    c.b *= 0.85;
    float vig = smoothstep(0.85, 0.3, length(v));
    c *= vig;
    gl_FragColor = vec4(c, 1.0);
}
