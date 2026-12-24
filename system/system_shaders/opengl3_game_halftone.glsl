#version 130
// Comic book halftone dots overlay - readable, subtle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec2 cell = mod(gl_FragCoord.xy, 5.0) - 2.5;
    float d = length(cell);
    float dot_ = smoothstep(2.4, 1.6, d * (0.6 + 0.6 * (1.0 - lum)));
    vec3 outc = mix(c, c * 0.65, dot_ * 0.35);
    gl_FragColor = vec4(outc, 1.0);
}
