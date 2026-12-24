#version 130
// 4x4 Bayer-ordered dither down to a 4-level retro palette.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float bayer4(vec2 p) {
    int x = int(mod(p.x, 4.0));
    int y = int(mod(p.y, 4.0));
    int i = x + y * 4;
    float m[16] = float[16](
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return m[i] / 16.0;
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float t = bayer4(gl_FragCoord.xy) - 0.5;
    c += t * (1.0 / 4.0);
    c = floor(c * 4.0) / 3.0;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
