#version 130
// Metal cascade — diagonal sweep of bright bands cascading slowly.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float s = (vUV.x + vUV.y) * 6.0 - uTime * 0.6;
    float bands = 0.5 + 0.5 * sin(s);
    float sheen = smoothstep(0.6, 1.0, bands) * 0.45;
    gl_FragColor = vec4(c + vec3(0.95, 0.95, 1.0) * sheen, 1.0);
}
