#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    float loopDuration = 25.0;
    float currentTime = mod(uTime, loopDuration);
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);

    normCoord.y = abs(normCoord.y);
    float dist = length(normCoord);
    float angle = atan(normCoord.y, normCoord.x);
    float spiralSpeed = 5.0;
    float inwardSpeed = currentTime / loopDuration;
    angle += (1.0 - smoothstep(0.0, 8.0, dist)) * currentTime * spiralSpeed;
    dist *= 1.0 - inwardSpeed;
    vec2 spiralCoord = vec2(cos(angle), sin(angle)) * tan(dist);
    spiralCoord = (spiralCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;
    gl_FragColor = texture2D(uTex, spiralCoord);
}
