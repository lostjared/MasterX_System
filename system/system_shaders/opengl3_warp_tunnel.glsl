#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
uniform sampler2D uTex;

vec4 xor_RGB(vec4 icolor, vec4 isourcex) {
    ivec4 isource = ivec4(isourcex * 255);
    ivec3 int_color;
    for(int i = 0; i < 3; ++i) {
        int_color[i] = int(255 * icolor[i]);
        int_color[i] ^= isource[i];
        if(int_color[i] > 255)
            int_color[i] %= 255;
        icolor[i] = float(int_color[i]) / 255.0;
    }
    icolor.a = 1.0;
return icolor;
}


void main() {
    vec2 uv = (vUV - 0.5) * (uResolution.x / uResolution.y, 1.0);
    float radius = length(uv);
    float warp = radius * 10.0 - uTime * 5.0;
    float angle = atan(uv.y, uv.x) + uTime;
    vec3 colorMix = 0.5 + 0.5 * cos(warp + vec3(0, 2, 4));
    float vignette = 0.3 / radius;
    gl_FragColor = vec4(colorMix * vignette, 1.0);
    gl_FragColor = xor_RGB(gl_FragColor, texture2D(uTex, vUV));
}
