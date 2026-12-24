#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float loop_dur = 20.0;
    float current_t = mod(uTime, loop_dur);
    vec2 uv = (vUV - 0.5) * (uResolution.x / uResolution.y, 1.0);
    float radius = length(uv);
    float angle = atan(uv.y, uv.x);
    float spiralSpeed = 1.0;
    angle += current_t * spiralSpeed;
    radius *= current_t;     vec2 spiralCoord = vec2(cos(angle), sin(angle)) * radius;

    vec2 transformedCoord = sin(spiralCoord * radius/2);
    
    vec2 finalCoord = transformedCoord * 0.5 + 0.5;
    gl_FragColor = texture2D(uTex, finalCoord);
}
