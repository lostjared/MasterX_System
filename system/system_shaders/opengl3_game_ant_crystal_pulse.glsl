#version 130
// Crystal pulse — gentle facet brightness pulse on highlights.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float pulse = 0.5 + 0.5 * sin(uTime * 1.4);
    float facet = smoothstep(0.40, 0.95, lum) * pulse;
    vec3 crystal = c + vec3(0.45, 0.70, 1.10) * facet * 0.65;
    crystal *= 1.0 + pulse * 0.10;
    gl_FragColor = vec4(crystal, 1.0);
}
