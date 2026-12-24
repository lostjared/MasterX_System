#version 130
// Soft dreamy glow - gaussian-ish blur added on top of the original.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 g = vec3(0.0);
    float total = 0.0;
    for (int i = -3; i <= 3; ++i) {
        for (int j = -3; j <= 3; ++j) {
            float w = exp(-(float(i*i + j*j)) * 0.18);
            g += texture2D(uTex, vUV + vec2(float(i), float(j)) * px * 1.5).rgb * w;
            total += w;
        }
    }
    g /= total;
    vec3 outc = c + g * 0.35;
    outc = (outc - 0.5) * 1.05 + 0.5;
    gl_FragColor = vec4(clamp(outc, 0.0, 1.0), 1.0);
}
