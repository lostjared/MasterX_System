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
    float trailLength = sin(8.0 * uTime);
    vec4 currentColor = texture2D(uTex, vUV);

    vec4 shadowColor1 = texture2D(uTex, vUV - vec2(sin(uTime), cos(uTime)) * 0.02 * pingPong(uTime, trailLength));
    vec4 shadowColor2 = texture2D(uTex, vUV - vec2(sin(uTime + 1.0), cos(uTime + 1.0)) * 0.04 * pingPong(uTime + 1.0, trailLength));
    vec4 shadowColor3 = texture2D(uTex, vUV - vec2(sin(uTime + 2.0), cos(uTime + 2.0)) * 0.06 * pingPong(uTime + 2.0, trailLength));

    vec4 shadowColor = (shadowColor1 + shadowColor2 + shadowColor3) / 3.0;

    gl_FragColor = mix(currentColor, shadowColor, 0.5);
}
