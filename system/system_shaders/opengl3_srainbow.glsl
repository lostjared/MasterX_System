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
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);
    float dispersion = 0.02;
    vec2 dir = normalize(uv);
    vec2 offset_r = vUV + dir * dispersion;
    vec2 offset_g = vUV;
    vec2 offset_b = vUV - dir * dispersion;
    float r = texture2D(uTex, offset_r).r;
    float g = texture2D(uTex, offset_g).g;
    float b = texture2D(uTex, offset_b).b;
    vec3 prism_color = vec3(r, g, b);
    float t = fract((angle / (2.0 * 3.14159)) + uTime * 0.1);
    vec3 rainbow_color = rainbow(t);
    float rainbow_factor = 0.5;
    vec3 final_color = mix(prism_color, rainbow_color, rainbow_factor);
    
    float time_t = pingPong(uTime, 4.0) + 2.0;
    
    gl_FragColor = vec4(sin(final_color * time_t), 1.0);
}

