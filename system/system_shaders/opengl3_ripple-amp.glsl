#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

float hash(float n) {
    return fract(sin(n) * 43758.5453123);
}

void main(void) {
    float yPos = gl_FragCoord.y / uResolution.y;
    float xPos = gl_FragCoord.x / uResolution.x;

    // Random phase per scanline
    float rndY = hash(floor(yPos * 200.0));
    float rndX = hash(floor(xPos * 150.0));

    // Faster wave motion
    float waveY = sin(yPos * (10.0 + rndY * 5.0) + uTime * (4.0 + rndX * 2.0));
    float waveX = cos(xPos * (8.0 + rndX * 4.0) + uTime * (3.0 + rndY * 2.0));

    // Slightly higher amplitude, with randomized modulation
    float amplitude = 0.025 + 0.015 * hash(floor(uTime * 0.5));
    vec2 offset = vec2(waveX, waveY) * amplitude;

    vec2 coord = clamp(vUV + offset, 0.001, 0.999);
    gl_FragColor = texture2D(uTex, coord);
}
