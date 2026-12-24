#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
 
vec2 vortexDistortion(vec2 uv, float time) {
    vec2 center = vec2(0.5, 0.5);
    vec2 offset = uv - center;
    float distance = length(offset);
    float angle = atan(offset.y, offset.x) + sin(time + distance * 10.0) * 0.5;
    return center + vec2(cos(angle), sin(angle)) * distance;
}

void main(void) {
    vec2 uv = vUV;
    uv = vortexDistortion(uv, uTime);
    uv.x = mod(uv.x + sin(uTime) * 0.2, 1.0);
    uv.y = mod(uv.y + cos(uTime) * 0.2, 1.0);
    vec4 texColor = texture2D(uTex, uv);
    texColor.r += sin(uTime * 10.0) * 0.1;
    texColor.g += cos(uTime * 15.0) * 0.1;
    texColor.b += sin(uTime * 20.0) * 0.1;
    float[16] rVals = float[16](0.0, 0.26, 0.5, 0.74, 1.0, 0.88, 0.62, 0.38, 0.14, 0.08, 0.22, 0.54, 0.78, 0.92, 0.96, 0.1);
    float[16] gVals = float[16](0.0, 0.13, 0.25, 0.37, 0.5, 0.44, 0.31, 0.19, 0.08, 0.13, 0.37, 0.44, 0.56, 0.69, 0.82, 0.96);
    float[16] bVals = float[16](0.0, 0.06, 0.13, 0.25, 0.38, 0.44, 0.56, 0.69, 0.82, 0.96, 0.74, 0.5, 0.25, 0.13, 0.06, 0.0);
    int idxR = int(floor(texColor.r * 15.0 + 0.5));
    int idxG = int(floor(texColor.g * 15.0 + 0.5));
    int idxB = int(floor(texColor.b * 15.0 + 0.5));
    vec3 quantizedColor = vec3(rVals[idxR], gVals[idxG], bVals[idxB]);
    gl_FragColor = vec4(quantizedColor, texColor.a);
}

