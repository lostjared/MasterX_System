#version 130
varying vec2 vUV; // Texture coordinates
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
 // Output gl_FragColor
uniform sampler2D uTex; // Scene texture
uniform float uTime; // Time variable for animation
uniform vec2 uResolution; // Screen resolution

void main() {
    vec2 uv = vUV;
    vec2 reflectedUV = vec2(uv.x, uv.y);
    float waveAmplitude = 0.5;
    float waveFrequency = 3.0;
    float waveSpeed = 2.0;
    reflectedUV.y += sin(reflectedUV.x * waveFrequency + uTime * waveSpeed) * waveAmplitude;

    reflectedUV = clamp(reflectedUV, 0.0, 1.0);
    vec4 reflectedColor = texture2D(uTex, reflectedUV);
    gl_FragColor = reflectedColor;
}
