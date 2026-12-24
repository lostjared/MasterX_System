#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    
    // Create distortion parameters
    float waveSpeed = 1.1;
    float waveIntensity = 0.26;
    float waveDensity =  8.0;
    
    // Generate horizontal and vertical distortions
    float horizontalDistortion = sin(uv.y * waveDensity + uTime * waveSpeed) * waveIntensity;
    float verticalDistortion = sin(uv.x * (waveDensity * 0.8) + uTime * waveSpeed * 1.2) * waveIntensity;
    
    // Apply distortion to texture coordinates
    uv.x += horizontalDistortion;
    uv.y += verticalDistortion;
    
    // Add radial distortion for more complex effect
    vec2 center = vec2(0.5);
    float distanceFromCenter = length(uv - center);
    float radialDistortion = sin(distanceFromCenter * 15.0 - uTime * 3.0) * 0.015;
    uv += (uv - center) * radialDistortion;

    gl_FragColor = texture2D(uTex, uv);
}