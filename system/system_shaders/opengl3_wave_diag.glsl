#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 normCoord = gl_FragCoord.xy / uResolution.xy;
float diagonalDistance = (normCoord.x + normCoord.y - 1.0) * sqrt(2.0);
    float antiDiagonalDistance = (normCoord.x - normCoord.y) * sqrt(2.0);
    float diagonalWave = sin((diagonalDistance + uTime) * 5.0); // Wave frequency and speed
    float antiDiagonalWave = cos((antiDiagonalDistance + uTime) * 5.0);
    float combinedWave = (diagonalWave + antiDiagonalWave) * 0.5;

    vec2 waveAdjusted = vec2(vUV.x + combinedWave * 0.202, vUV.y + combinedWave * 0.202);
    
    gl_FragColor = texture2D(uTex, waveAdjusted);
}
