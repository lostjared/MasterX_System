#version 130
// Cel-shaded look: posterize colors + Sobel ink outlines.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float lum(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main(void) {
    vec2 px = 1.0 / uResolution;
    float tl = lum(texture2D(uTex, vUV + px * vec2(-1, -1)).rgb);
    float t  = lum(texture2D(uTex, vUV + px * vec2( 0, -1)).rgb);
    float tr = lum(texture2D(uTex, vUV + px * vec2( 1, -1)).rgb);
    float l  = lum(texture2D(uTex, vUV + px * vec2(-1,  0)).rgb);
    float r  = lum(texture2D(uTex, vUV + px * vec2( 1,  0)).rgb);
    float bl = lum(texture2D(uTex, vUV + px * vec2(-1,  1)).rgb);
    float b  = lum(texture2D(uTex, vUV + px * vec2( 0,  1)).rgb);
    float br = lum(texture2D(uTex, vUV + px * vec2( 1,  1)).rgb);
    float gx = -tl - 2.0*l - bl + tr + 2.0*r + br;
    float gy = -tl - 2.0*t - tr + bl + 2.0*b + br;
    float edge = smoothstep(0.4, 0.9, length(vec2(gx, gy)));
    vec3 c = texture2D(uTex, vUV).rgb;
    c = floor(c * 5.0 + 0.5) / 5.0;
    c *= (1.0 - edge);
    gl_FragColor = vec4(c, 1.0);
}
