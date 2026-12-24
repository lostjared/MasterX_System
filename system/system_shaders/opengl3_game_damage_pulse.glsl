#version 130
// Slow red pulse on the edges - "low health" feedback.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 v = vUV - 0.5;
    float r = dot(v, v);
    float pulse = 0.5 + 0.5 * sin(uTime * 2.4);
    float edge = smoothstep(0.10, 0.32, r);
    vec3 red = vec3(0.85, 0.05, 0.05);
    c = mix(c, mix(c * 0.7, red, 0.55), edge * pulse);
    gl_FragColor = vec4(c, 1.0);
}
