#version 130
// Ice ripple — cool blue tint with soft expanding ripple highlights.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    float r = length(p);
    float ripple = sin(r * 30.0 - uTime * 1.6);
    ripple = smoothstep(0.7, 1.0, ripple) * smoothstep(0.6, 0.0, r) * 0.55;
    vec3 ice = mix(c, c * vec3(0.78, 0.95, 1.20), 0.55);
    gl_FragColor = vec4(ice + vec3(0.7, 0.9, 1.0) * ripple, 1.0);
}
