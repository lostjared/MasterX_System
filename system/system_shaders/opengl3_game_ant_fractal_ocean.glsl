#version 130
// Fractal ocean — soft blue tint with slow undulating wave bands.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * 4.0;
    float w = sin(p.x + uTime * 0.4) * 0.5 + sin(p.y * 1.3 + uTime * 0.3) * 0.5;
    w = w * 0.5 + 0.5;
    vec3 ocean = mix(vec3(0.05, 0.25, 0.55), vec3(0.35, 0.75, 1.10), w);
    gl_FragColor = vec4(mix(c, c * ocean * 2.2, 0.50), 1.0);
}
