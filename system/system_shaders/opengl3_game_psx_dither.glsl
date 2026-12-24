#version 130
// PSX-style dithered low-bit gl_FragColor.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float bayer[16] = float[](
        0.0, 8.0, 2.0,10.0,
       12.0, 4.0,14.0, 6.0,
        3.0,11.0, 1.0, 9.0,
       15.0, 7.0,13.0, 5.0);
    int idx = int(mod(gl_FragCoord.x, 4.0)) + int(mod(gl_FragCoord.y, 4.0)) * 4;
    float t = (bayer[idx] / 16.0 - 0.5) / 16.0;
    c += t;
    c = floor(c * 16.0) / 15.0;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
