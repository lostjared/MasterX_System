#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
float noise(vec2 st) {
    return fract(sin(dot(st.xy, vec2(12.9898,78.233))) * 43758.5453123);
}

void main(void) {
    vec2 uv = vUV;
    float time = uTime * 0.5;
    float noiseValue = noise(uv * 10.0 + time);
    vec2 heatWaveOffset = vec2(noiseValue - 0.5, 0.0) * 0.02;
    
    float time_t = mod(uTime, 10);
    vec2 nuv = uv + sin(heatWaveOffset * time_t);

    
    vec4 texColor = texture2D(uTex, nuv);
    gl_FragColor = texColor;
}

