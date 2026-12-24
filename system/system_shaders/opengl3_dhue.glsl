#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}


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
    vec2 uv = (vUV - 0.5) * uResolution / min(uResolution.x, 
uResolution.y);
    float dist = length(uv);
    float ripple = sin(dist * 12.0 - pingPong(uTime, 10.0) * 10.0) * exp(-dist * 4.0);
    vec4 sampledColor = texture2D(uTex, vUV + ripple * 0.01);
    float hueShift = pingPong(uTime, 10.0) * ripple * 2.0;
    gl_FragColor = adjustHue(sampledColor, hueShift);
}

