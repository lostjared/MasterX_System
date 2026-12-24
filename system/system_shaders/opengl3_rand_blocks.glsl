#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 glitchOffset(vec2 uv, float intensity) {
    float glitchX = rand(uv) * intensity * sin(uTime);
    float glitchY = rand(uv + vec2(1.0, 1.0)) * intensity * cos(uTime);
    return uv + vec2(glitchX, glitchY);
}

void main() {
    vec2 uv = vUV;
    float blockSize = 0.1;
    vec2 blockCoord = floor(uv / blockSize);
    vec2 localCoord = fract(uv / blockSize);
    float randomSeed = rand(blockCoord);
    if (randomSeed > 0.5) {
        uv = glitchOffset(uv, 0.05);
    }
    vec3 texColor = texture2D(uTex, uv).rgb;
    vec3 glitchColor = texColor * (1.0 + 0.5 * sin(uTime * 10.0 + randomSeed * 6.28));
    gl_FragColor = mix(vec4(texColor, 1.0), vec4(glitchColor, 1.0), 0.5);
}

