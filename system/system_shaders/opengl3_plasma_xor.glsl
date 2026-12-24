#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
float PI = 3.1415926535897932384626433832795;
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
    vec2 uv = (vUV - 0.5) * 2.0;
    uv.x *= uResolution.x / uResolution.y;
    float plasma = 0.0;
    plasma += sin((uv.x + uTime) * 5.0);
    plasma += sin((uv.y + uTime) * 5.0);
    plasma += sin((uv.x + uv.y + uTime) * 5.0);
    plasma += cos(length(uv + uTime) * 10.0);
    plasma *= 0.25;
    vec3 col;
    col.r = cos(plasma * PI + uTime * 0.2) * 0.5 + 0.5;
    col.g = sin(plasma * PI + uTime * 0.2) * 0.5 + 0.5;
    col.b = sin(plasma * PI + uTime * 0.4) * 0.5 + 0.5;
    gl_FragColor = vec4(col, 1.0);
    gl_FragColor = xor_RGB(gl_FragColor, texture2D(uTex, vUV));
}


