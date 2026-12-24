#version 130
// Subtle chrome wave sheen — gentle bright band sweeps across screen.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float band = sin(p.x * 4.0 + p.y * 2.0 + uTime * 0.6);
    float sheen = smoothstep(0.65, 1.0, band) * 0.55;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 chrome = mix(c, vec3(lum) * vec3(0.90, 0.97, 1.12), 0.45);
    chrome += sheen * vec3(0.9, 0.95, 1.0);
    gl_FragColor = vec4(chrome, 1.0);
}
