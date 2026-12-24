#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float bands = 18.0;
    float shell = floor((-log(r) * 1.4 + uTime * 1.8) * bands) / bands;
    float sector = floor((a / TAU + 0.5) * 16.0) / 16.0;
    float jump = sin(shell * 37.0 + sector * 61.0 + uTime * 5.0);
    float qa = a + 1.1 / r + shell * 2.6 + jump * 0.22;
    vec2 uv0 = fract(vec2(qa / TAU * 3.0 + shell, shell + sector * 4.0));
    vec2 uv1 = fract(vec2(-qa / TAU * 2.0 + shell, shell * 1.17 - sector * 3.0));
    vec4 c0 = texture2D(uTex, uv0);
    vec4 c1 = texture2D(uTex, uv1);
    float gate = step(0.0, jump);
    vec3 rgb = mix(c0.rgb, c1.bgr, 0.3 + gate * 0.35);
    rgb *= 0.75 + 0.35 * abs(jump);
    gl_FragColor = vec4(rgb, c0.a);
}
