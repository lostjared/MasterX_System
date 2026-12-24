#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float noise(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main(void) {
    vec2 uv = vUV;
    float n = noise(uv * uTime);
    float offset = sin(uv.y * 10.0 + uTime) * 0.1;
    uv.x += offset * n;
    vec4 texColor = texture2D(uTex, uv);
    float stripe = step(0.5, fract(uv.y * 80.0 + uTime));
    texColor.rgb *= stripe;
    texColor.rgb += n * 0.2;
    gl_FragColor = 1.0-texColor;
    gl_FragColor.a = 1.0;
}
