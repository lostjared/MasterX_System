#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    
    vec2 pos = vUV;
    
    float wave_x = sin((vUV.x + uTime) * 5.0);
    float wave_y = cos((vUV.y + uTime) * 8.0);

    pos.x += wave_x;
    pos.y += wave_y;
    gl_FragColor = texture2D(uTex, sin(pos * uTime));
}
