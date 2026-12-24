#version 130
// Metal opal — iridescent rainbow shift on bright pixels (oil-slick look).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float h = lum + vUV.x * 0.2 + vUV.y * 0.15 + uTime * 0.05;
    vec3 opal = 0.5 + 0.5 * cos(6.28318 * (h + vec3(0.0, 0.33, 0.67)));
    float mask = smoothstep(0.30, 0.85, lum);
    gl_FragColor = vec4(mix(c, c * (0.5 + 1.1 * opal), mask * 0.75), 1.0);
}
