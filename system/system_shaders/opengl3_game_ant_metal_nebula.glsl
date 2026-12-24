#version 130
// Metal nebula — cloudy gl_FragColor washes drift across, very subtle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float n = sin(vUV.x * 3.0 + uTime * 0.2) * 0.5 + sin(vUV.y * 4.0 - uTime * 0.15) * 0.5;
    n = n * 0.5 + 0.5;
    vec3 neb = mix(vec3(0.65, 0.20, 0.95), vec3(0.20, 0.55, 1.10), n);
    gl_FragColor = vec4(c + neb * 0.40, 1.0);
}
