#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec2 pseudoRandomDirection(float time) {
    return normalize(vec2(sin(time * 1.3), cos(time * 1.7)));
}

void main(void) {
    vec2 centeredCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);

    float dist = length(centeredCoord);
    vec2 spiralDir = pseudoRandomDirection(uTime + dist * 5.0);     float angle = atan(centeredCoord.y, centeredCoord.x) + uTime * 2.0;
    float radius = dist * (1.0 + 0.1 * sin(uTime * 3.0 + dist * 10.0));
    vec2 spiralCoord = vec2(cos(angle), sin(angle)) * radius * 0.5 + spiralDir * 0.1 * sin(uTime * 2.0);
    
    spiralCoord = (spiralCoord / vec2(uResolution.x / uResolution.y, 1.0) + 1.0) / 2.0;

    gl_FragColor = texture2D(uTex, spiralCoord);
}

