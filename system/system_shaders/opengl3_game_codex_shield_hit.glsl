#version 130
// Shield hit: hex energy shimmer with a pulsing blue edge flash.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    float r = length(p);
    float hex = abs(sin((p.x * 18.0 + p.y * 10.0) + uTime * 4.0));
    hex *= abs(sin((p.x * -18.0 + p.y * 10.0) - uTime * 3.2));
    float ring = exp(-pow((r - mod(uTime * 0.45, 0.9)) * 18.0, 2.0));
    vec3 c = texture2D(uTex, vUV + normalize(p + 1e-5) * ring * 0.025).rgb;
    vec3 shield = vec3(0.2, 0.75, 1.0) * (pow(hex, 10.0) * 0.45 + ring * 0.9);
    gl_FragColor = vec4(c + shield, 1.0);
}
