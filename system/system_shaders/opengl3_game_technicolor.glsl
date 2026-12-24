#version 130
// Two-strip Technicolor (red/cyan biased).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float r = c.r;
    float gb = (c.g + c.b) * 0.5;
    vec3 strip = vec3(r * 1.10, gb * 0.95, gb * 1.05);
    strip = (strip - 0.5) * 1.10 + 0.5;
    gl_FragColor = vec4(clamp(strip, 0.0, 1.0), 1.0);
}
