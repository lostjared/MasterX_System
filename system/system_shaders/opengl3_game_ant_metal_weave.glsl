#version 130
// Metal weave — interlocking diagonal weave pattern overlay.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * uResolution / 18.0;
    float w1 = sin((p.x + p.y) * 3.14159);
    float w2 = sin((p.x - p.y) * 3.14159);
    float weave = max(smoothstep(0.6, 1.0, w1), smoothstep(0.6, 1.0, w2)) * 0.40;
    gl_FragColor = vec4(c + vec3(0.95, 0.97, 1.10) * weave, 1.0);
}
