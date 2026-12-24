#version 130
// Bullet-time: desaturate + cool blue grade + soft radial blur from center.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 dir = vUV - 0.5;
    vec3 acc = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < 8; ++i) {
        float t = float(i) / 8.0;
        float k = 1.0 - t * 0.04;
        vec3 s = texture2D(uTex, 0.5 + dir * k).rgb;
        float w = 1.0 - t;
        acc += s * w;
        total += w;
    }
    vec3 c = acc / total;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 cool = mix(vec3(lum), c, 0.35) * vec3(0.85, 0.95, 1.15);
    gl_FragColor = vec4(cool, 1.0);
}
