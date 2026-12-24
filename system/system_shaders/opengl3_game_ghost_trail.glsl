#version 130
// Ghost afterimage: fake echo trail by sampling several time-shifted offsets.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 acc = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < 5; ++i) {
        float t = float(i) / 4.0;
        vec2 off = vec2(sin(uTime + t * 3.0), cos(uTime * 0.8 + t * 3.0)) * 0.012 * t;
        vec3 s = texture2D(uTex, vUV + off).rgb;
        float w = 1.0 - t * 0.85;
        acc += s * w * (1.0 - 0.2 * t * vec3(0.0, 0.6, 1.2));
        total += w;
    }
    vec3 c = acc / total;
    gl_FragColor = vec4(c * vec3(0.9, 1.0, 1.1), 1.0);
}
