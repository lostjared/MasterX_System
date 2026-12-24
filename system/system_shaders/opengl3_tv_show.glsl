#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float noise(float x) {
    return fract(sin(x) * 43758.5453);
}

void main(void) {
    vec2 uv = vUV;

    vec2 center = uv - 0.5;
    uv = uv + center * (0.02 * sin(uTime * 1.5));

    float timeBasedNoise = noise(uTime * 10.0) * 0.05;
    float spatialNoise = noise(uv.y * 10.0 + uTime * 5.0) * 0.05;
    float combinedNoise = timeBasedNoise + spatialNoise;

    vec3 texColor = texture2D(uTex, uv).rgb;
    float gray = dot(texColor, vec3(0.299, 0.587, 0.114));
    texColor = vec3(gray);

    texColor = texColor * (1.0 - combinedNoise);

    gl_FragColor = vec4(texColor, 1.0);
}
