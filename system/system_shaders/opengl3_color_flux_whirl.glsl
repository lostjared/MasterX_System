#version 130
uniform float uTime;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform sampler2D uTex;
varying vec2 vUV;
vec4 xor_RGB(vec4 icolor, vec4 source) {
    ivec3 int_color;
    ivec4 isource = ivec4(source * 255);
    for (int i = 0; i < 3; ++i) {
        int_color[i] = int(255 * icolor[i]);
        int_color[i] = int_color[i] ^ isource[i];
        if (int_color[i] > 255)
            int_color[i] = int_color[i] % 255;
        icolor[i] = float(int_color[i]) / 255;
    }
    icolor.a = 1.0;
return icolor;
}

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main() {
    vec2 uv = vUV - 0.5;
    uv.y *= uResolution.y / uResolution.x;
    float intensity = pingPong(uTime, 10.0);
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);
    float swirl = sin(uTime * 0.5) * 0.5 + 0.5;
    angle += intensity * swirl * sin(radius * 10.0 + uTime);
    uv = vec2(cos(angle), sin(angle)) * radius;
    vec4 texColor = texture2D(uTex, uv + 0.5);
    float fluctuation = sin(uTime * 2.0) * 0.5 + 0.5;
    vec4 fluctuatedColor = vec4(mix(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), fluctuation), 1.0);
    vec4 xorResult = xor_RGB(texColor, fluctuatedColor);
    gl_FragColor = mix(texColor, xorResult, 0.5);
}

