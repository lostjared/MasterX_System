#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main(void) {
    vec2 uv = vUV;
    float boil = sin(uv.y * 20.0 + uTime * 6.0) * 0.2 * uTime;
    boil += cos(uv.x * 30.0 + uTime * 4.0) * 0.2 * uTime;
    boil += sin((uv.x + uv.y) * 25.0 + uTime * 5.0) * 0.1 * uTime;
    uv.y += boil;
    uv.x += boil;
    float time_t = pingPong(uTime, 10.0);
    vec4 distorted = texture2D(uTex, sin(uv * time_t));
    vec4 baseTexture = texture2D(uTex, vUV);
    gl_FragColor = mix(baseTexture, distorted, 0.5);
}
