#version 130
// Very soft motion-blur fake using mild horizontal blur (preserves picture).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 acc = vec3(0.0);
    float total = 0.0;
    for (int i = -3; i <= 3; ++i) {
        float w = exp(-float(i*i) * 0.3);
        acc += texture2D(uTex, vUV + vec2(float(i) * px.x * 1.2, 0.0)).rgb * w;
        total += w;
    }
    gl_FragColor = vec4(acc / total, 1.0);
}
