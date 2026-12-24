#version 130
// Soft fog overlay - distance-y based mist using vertical gradient.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float fogAmt = smoothstep(0.2, 0.85, 1.0 - vUV.y) * 0.35;
    vec3 fog = vec3(0.78, 0.82, 0.88);
    c = mix(c, fog, fogAmt);
    vec2 v = vUV - 0.5;
    c *= mix(0.85, 1.0, smoothstep(0.6, 0.05, dot(v, v)));
    gl_FragColor = vec4(c, 1.0);
}
