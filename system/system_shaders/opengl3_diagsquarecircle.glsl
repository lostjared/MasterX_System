#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 rotate(vec2 p, float angle) {
    float s = sin(angle);
    float c = cos(angle);
    return vec2(c * p.x - s * p.y, s * p.x + c * p.y);
}

void main() {
    vec2 uv = vUV;
    float squareSize = sin(0.2 * uTime);
    vec2 gridCoord = floor(uv / squareSize);
    vec2 localCoord = fract(uv / squareSize);

    float diag = mod(gridCoord.x + gridCoord.y, 2.0);
    

    if (diag == 0.0) {
        float angle = uTime + gridCoord.x * 0.5 + gridCoord.y * 0.5;
        localCoord = rotate(localCoord - 0.5, angle) + 0.5;
        uv = fract(gridCoord * squareSize + localCoord);
    }

    vec4 texColor = texture2D(uTex, uv);
    gl_FragColor = texColor;
}

