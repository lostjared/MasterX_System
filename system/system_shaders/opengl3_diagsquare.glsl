#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
    vec2 uv = vUV;
    float squareSize = 0.2;
    vec2 gridCoord = floor(uv / squareSize);
    vec2 localCoord = fract(uv / squareSize);

    float diag = mod(gridCoord.x + gridCoord.y, 2.0);
    vec4 texColor = texture2D(uTex, uv);

    if (diag == 0.0) {
        float shift = sin(uTime + gridCoord.x * 0.5) * 0.1;
        localCoord.x += shift; 
        uv = fract(gridCoord * squareSize + localCoord);
        texColor = texture2D(uTex, uv);
    }

    gl_FragColor = texColor;
}

