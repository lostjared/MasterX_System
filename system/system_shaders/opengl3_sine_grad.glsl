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

vec3 rainbow(float t) {
    float r = sin(6.28318 * t + 0.0);
    float g = sin(6.28318 * t + 2.09439);
    float b = sin(6.28318 * t + 4.18878);
    return vec3(r, g, b) * 0.5 + 0.5;
}

void main(void) {
    float scale = 5.0;
    float speed = 0.2;
    float gradient_pos = 0.5 + 0.5 * sin((vUV.x * scale + vUV.y * scale) + uTime * speed);
    vec3 color_gradient = rainbow(gradient_pos);

    float time_t = pingPong(uTime, 10.0) + 2.0;
    vec4 ctx = texture2D(uTex, vUV);
    gl_FragColor = vec4(sin(ctx.rgb * time_t), ctx.a);
    gl_FragColor = mix(gl_FragColor, vec4(color_gradient, 1.0), 0.5);
}
