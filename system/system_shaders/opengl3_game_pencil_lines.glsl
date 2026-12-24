#version 130
// Pencil sketch overlay - lightly multiplied edges, image still visible.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float gx = dot(texture2D(uTex, vUV + vec2(px.x, 0)).rgb - texture2D(uTex, vUV - vec2(px.x, 0)).rgb, vec3(0.333));
    float gy = dot(texture2D(uTex, vUV + vec2(0, px.y)).rgb - texture2D(uTex, vUV - vec2(0, px.y)).rgb, vec3(0.333));
    float edge = clamp(sqrt(gx*gx + gy*gy) * 4.0, 0.0, 1.0);
    vec3 outc = c * (1.0 - edge * 0.55);
    gl_FragColor = vec4(outc, 1.0);
}
