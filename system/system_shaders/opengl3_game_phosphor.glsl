#version 130
// Simulated CRT phosphor afterglow using mild blur and additive ghost.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 ghost = (texture2D(uTex, vUV + vec2(px.x, 0.0)).rgb +
                  texture2D(uTex, vUV - vec2(px.x, 0.0)).rgb +
                  texture2D(uTex, vUV + vec2(0.0, px.y)).rgb +
                  texture2D(uTex, vUV - vec2(0.0, px.y)).rgb) * 0.25;
    vec3 outc = c + max(ghost - 0.55, 0.0) * 0.6;
    float scan = 0.92 + 0.08 * sin(gl_FragCoord.y * 1.2);
    gl_FragColor = vec4(outc * scan, 1.0);
}
