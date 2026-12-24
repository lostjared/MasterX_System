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
    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    uv = uv - floor(uv);     
    float len = length(uv);
    float time_t = pingPong(uTime, 10.0);
    float bubble = smoothstep(0.8, 1.0, 1.0 - len);
    bubble = sin(bubble * time_t);    
    vec2 distort = uv * (1.0 + 0.1 * sin(uTime + len * 20.0));
    distort = sin(distort * time_t);
    vec4 texColor = texture2D(uTex, distort * 0.5 + 0.5);
    gl_FragColor = mix(texColor, vec4(1.0, 1.0, 1.0, 1.0), bubble);
}
