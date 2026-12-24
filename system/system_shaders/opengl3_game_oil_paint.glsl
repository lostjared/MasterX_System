#version 130
// Soft painterly look using a small Kuwahara-style box average.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec4 boxAvg(vec2 origin, vec2 px) {
    vec3 sum = vec3(0.0);
    vec3 sumSq = vec3(0.0);
    for (int x = 0; x < 3; ++x) {
        for (int y = 0; y < 3; ++y) {
            vec3 s = texture2D(uTex, origin + vec2(float(x), float(y)) * px).rgb;
            sum += s;
            sumSq += s * s;
        }
    }
    vec3 mean = sum / 9.0;
    vec3 var = abs(sumSq / 9.0 - mean * mean);
    return vec4(mean, var.r + var.g + var.b);
}

void main(void) {
    vec2 px = 1.5 / uResolution;
    vec4 q0 = boxAvg(vUV + vec2(-2.0, -2.0) * px, px);
    vec4 q1 = boxAvg(vUV + vec2( 0.0, -2.0) * px, px);
    vec4 q2 = boxAvg(vUV + vec2(-2.0,  0.0) * px, px);
    vec4 q3 = boxAvg(vUV + vec2( 0.0,  0.0) * px, px);
    vec4 best = q0;
    if (q1.a < best.a) best = q1;
    if (q2.a < best.a) best = q2;
    if (q3.a < best.a) best = q3;
    gl_FragColor = vec4(best.rgb, 1.0);
}
