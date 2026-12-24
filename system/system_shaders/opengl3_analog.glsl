#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 analogEffect(vec2 uv) {
    vec3 col = texture2D(uTex, uv).rgb;

    float offset = 0.002;
    col.r = texture2D(uTex, uv + vec2(offset, 0.0)).r;
    col.b = texture2D(uTex, uv - vec2(offset, 0.0)).b;

    float noise = fract(sin(dot(uv.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453);
    col += noise * 0.05;

    float scanline = sin(uv.y * uResolution.y * 3.0 + uTime * 20.0) * 0.05;
    col -= vec3(scanline);

    float vignette = 1.0 - smoothstep(0.8, 1.0, length(uv - 0.5) * 1.5);
    col *= vignette;

    return col;
}

void main(void) {
    vec2 uv = vUV;
    vec3 col = analogEffect(uv);
    gl_FragColor = vec4(col, 1.0);
}
