#version 130
// Metal storm — random global flicker like a stormy sky, mild.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float x) { return fract(sin(x) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float t = floor(uTime * 8.0);
    float flick = hash(t);
    float spike = step(0.85, flick);
    vec3 storm = c * (1.0 + spike * 0.55);
    float top = smoothstep(0.7, 0.0, vUV.y);
    storm += vec3(0.7, 0.85, 1.10) * spike * top * 0.30;
    gl_FragColor = vec4(storm, 1.0);
}
