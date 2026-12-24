#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    
    float loop_dur = 15.0;
    float current_t = mod(uTime, loop_dur);
 
    vec2 uv = (vUV - 0.5) * (uResolution.x / uResolution.y, 1.0);
    float radius = length(uv) * current_t;
    vec2 coord = sin(vUV*uTime * radius/2);
       
    
    gl_FragColor = texture2D(uTex, coord);
}
