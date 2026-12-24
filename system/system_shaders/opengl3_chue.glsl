#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec4 adjustHue(vec4 gl_FragColor, float angle) {
    float U = cos(angle);
    float W = sin(angle);
    mat3 rotationMatrix = mat3(
        0.299, 0.587, 0.114,
        0.299, 0.587, 0.114,
        0.299, 0.587, 0.114
    ) + mat3(
        0.701, -0.587, -0.114,
        -0.299, 0.413, -0.114,
        -0.3, -0.588, 0.886
    ) * U + mat3(
        0.168, 0.330, -0.497,
        -0.328, 0.035, 0.292,
        1.25, -1.05, -0.203
    ) * W;
    return vec4(rotationMatrix * gl_FragColor.rgb, gl_FragColor.a);
}

void main() {
    vec2 uv = vUV;
    vec4 sampledColor = texture2D(uTex, uv);
    float hueShift = sin(uv.x * 10.0 + uv.y * 10.0 + uTime);
    vec4 adjustedColor = adjustHue(sampledColor, hueShift);
    gl_FragColor = adjustedColor;
}

