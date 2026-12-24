#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution; 
uniform float uTime;
void main(void) {
    vec2 normCoord = vUV;
    float waveAmplitude = 0.15;
    float waveFrequency = 15.0;
    float waveSpeed = 8.0;
    float phase = sin(uTime * 0.5) * 3.14;
    float yWave = sin((normCoord.x + phase) * waveFrequency - (uTime * waveSpeed)) * waveAmplitude;

    vec2 wavedCoord = vec2(normCoord.x, normCoord.y + yWave);
    gl_FragColor = texture2D(uTex, wavedCoord);
}
