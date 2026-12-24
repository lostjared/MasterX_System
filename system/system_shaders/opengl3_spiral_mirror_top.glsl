#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);

    if (normCoord.y < 0.0) {
        normCoord.y = -normCoord.y;
    }
    float dist = length(normCoord);
    float angle = atan(normCoord.y, normCoord.x);
    float spiralAmount = uTime;
    angle += spiralAmount;
    dist = mix(dist, 1.0 - dist, sin(spiralAmount * 0.5));
    vec2 spiralCoord = vec2(cos(angle), sin(angle)) * dist;

    float scale = 1.0 + sin(spiralAmount * 0.2) * 0.5;
    spiralCoord *= scale;
    spiralCoord = (spiralCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;

    gl_FragColor = texture2D(uTex, spiralCoord);
}
