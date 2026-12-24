#version 130
// Center-sharp, edges blurred. Cinematic depth-of-field fake.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec2 v = vUV - 0.5;
    float k = smoothstep(0.05, 0.45, dot(v, v));
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -2; i <= 2; ++i) {
        for (int j = -2; j <= 2; ++j) {
            vec2 o = vec2(float(i), float(j)) * px * (1.5 + 4.0 * k);
            float w = exp(-(float(i*i + j*j)) * 0.4);
            sum += texture2D(uTex, vUV + o).rgb * w;
            total += w;
        }
    }
    gl_FragColor = vec4(sum / total, 1.0);
}
