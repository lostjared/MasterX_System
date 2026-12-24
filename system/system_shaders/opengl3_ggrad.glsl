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
    float time_t = pingPong(uTime, 7.0);
    vec3 neonPurple = vec3(199.0/255.0, 0.0, 1.0);
    vec3 neonPink   = vec3(1.0, 0.0, 127.0/255.0);
    vec3 gradientColor = mix(neonPink, neonPurple, vUV.y);
    gl_FragColor = mix(vec4(sin(gradientColor * time_t), 1.0), texture2D(uTex, vUV), 0.5);
}
