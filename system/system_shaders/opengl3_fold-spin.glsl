#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);

    float spiralTime = mod(uTime, 4.0);
    float maxRadius = sqrt(2.0); 
    if (spiralTime < 2.0) {
        radius = mix(radius, maxRadius, spiralTime / 2.0);
    } else {
        radius = mix(maxRadius, radius, (spiralTime - 2.0) / 2.0);
    }
    angle += spiralTime * 3.14159;

    uv = vec2(cos(angle), sin(angle)) * radius;
    uv = (uv + 1.0) / 2.0;

    gl_FragColor = texture2D(uTex, uv);
}
