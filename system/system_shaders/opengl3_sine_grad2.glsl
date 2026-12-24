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
    float swirl_strength = 0.1;
    float swirl_speed = 1.0;
    float angle = swirl_speed * uTime + length(vUV - 0.5);
    vec2 swirl_offset = vec2(cos(angle), sin(angle)) * swirl_strength;
    vec2 swirl_tc = vUV + swirl_offset;
    swirl_tc = clamp(swirl_tc, vec2(0.0), vec2(1.0));
    float scale = 5.0;
    float speed = 0.2;
    float gradient_pos = 0.5 + 0.5 * sin((swirl_tc.x * scale + swirl_tc.y * scale) + uTime * speed);
    vec3 color_gradient = rainbow(gradient_pos);
    vec4 ctx = texture2D(uTex, swirl_tc);
    gl_FragColor = vec4(sin(ctx.rgb * uTime), ctx.a);
    gl_FragColor = mix(gl_FragColor, vec4(color_gradient, 1.0), 0.5);
}
