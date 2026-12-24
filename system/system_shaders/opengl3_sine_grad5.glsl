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
    vec2 center = vec2(0.5, 0.5);
    vec2 dir = vUV - center;
    float dist = length(dir);
    float angle = atan(dir.y, dir.x);
    float radius = dist + sin(uTime * 2.0 + dist * 10.0) * 0.05;
    vec2 spiral_offset = vec2(cos(angle), sin(angle)) * radius;
    vec2 spiral_tc = center + spiral_offset;
    spiral_tc = clamp(spiral_tc, vec2(0.0), vec2(1.0));
    float gradient_pos = mod(dist * 3.0 - uTime * 0.5, 1.0);
    vec3 color_gradient = rainbow(gradient_pos);
    vec4 ctx = texture2D(uTex, vUV);
    float time_t = pingPong(uTime, 10.0) + 2.0;
    gl_FragColor = mix(sin(ctx * time_t), vec4(color_gradient, 1.0), 0.5);
    gl_FragColor.a = 1.0;
}


