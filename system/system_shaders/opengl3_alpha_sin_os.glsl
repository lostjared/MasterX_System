#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float value, float range) {
    float modValue = mod(value, 2.0 * range);
    return range - abs(modValue - range);
}


void main() {
    vec2 uv = vUV;
    vec4 pixelColor = texture2D(uTex, uv);
    float scale = 0.5 + 0.5 * pingPong(uTime, 8.0) + 1.5;
    vec4 scaledColor = mod(pixelColor * scale, 1.0);
    gl_FragColor = scaledColor;
    gl_FragColor.a = 1.0;
}
