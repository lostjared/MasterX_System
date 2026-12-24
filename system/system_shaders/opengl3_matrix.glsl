// matrix
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
#version 130
varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    float time_t = mod(uTime, 10.0);
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float refractionIndex = time_t * 0.5;
    float radius = 1.0 * tan(time_t);
    float distSquared = dot(normCoord, normCoord);
    normCoord *= 1.0 + refractionIndex * distSquared;
    vec2 coord = tan(normCoord * time_t) / vec2(uResolution.x / uResolution.y, 1.0) * 0.5 + 0.5;
    gl_FragColor = texture2D(uTex, coord);
}
