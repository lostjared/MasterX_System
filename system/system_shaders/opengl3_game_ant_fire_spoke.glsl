#version 130
// Fire spoke — slow radial warm glow from screen center.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float a = atan(p.y, p.x);
    float r = length(p);
    float spokes = 0.5 + 0.5 * sin(a * 8.0 + uTime * 0.4);
    float glow = smoothstep(0.7, 0.0, r) * spokes;
    vec3 fire = vec3(1.0, 0.55, 0.20) * glow * 0.55;
    gl_FragColor = vec4(c + fire, 1.0);
}
