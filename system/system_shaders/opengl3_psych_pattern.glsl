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


float kaleido(vec2 uv) {
    uv = uv * 2.0 - 1.0;
    float angle = atan(uv.y, uv.x) + uTime;
    float radius = length(uv);
    angle = mod(angle, 3.14159 / 4.0) * 8.0;
    return abs(cos(angle * radius * 10.0 - uTime * 4.0));
}

vec3 colorCycle(float t) {
    return vec3(
        sin(t * 2.0 + 0.0) * 0.5 + 0.5,
        sin(t * 2.0 + 2.09439) * 0.5 + 0.5,
        sin(t * 2.0 + 4.18879) * 0.5 + 0.5
    );
}

void main() {
    vec2 uv = vUV - 0.5;
    uv.x *= uResolution.x / uResolution.y;
    float pattern = kaleido(uv);
    vec3 col = colorCycle(pattern + uTime);
    gl_FragColor = vec4(col, 1.0);
    gl_FragColor = xor_RGB(gl_FragColor, texture2D(uTex, vUV));
}
