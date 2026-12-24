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
    vec4 color_solid = vec4(0.3, 0.1, 0.8, 1.0);
    float time_t = pingPong(uTime, 10.0) + 2.0;
    vec4 ctx = texture2D(uTex, vUV);
    gl_FragColor = vec4(sin(ctx.rgb * time_t) , ctx.a);
    gl_FragColor = mix(gl_FragColor, color_solid, 0.5);
}
