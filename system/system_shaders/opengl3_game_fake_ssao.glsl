#version 130
// Subtle screen-space ambient occlusion fake using local darkening of edges.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    float lumC = dot(c, vec3(0.299, 0.587, 0.114));
    float occ = 0.0;
    for (int i = 0; i < 8; ++i) {
        float a = float(i) * 0.7853981;
        vec2 o = vec2(cos(a), sin(a)) * px * 2.0;
        float lumS = dot(texture2D(uTex, vUV + o).rgb, vec3(0.299, 0.587, 0.114));
        occ += max(0.0, lumC - lumS);
    }
    occ = clamp(occ * 0.9, 0.0, 0.45);
    gl_FragColor = vec4(c * (1.0 - occ), 1.0);
}
