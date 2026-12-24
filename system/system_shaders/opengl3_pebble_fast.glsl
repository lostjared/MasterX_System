#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 normCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);

    float dist = length(normCoord);
    float maxRippleRadius = 25.0;
    float rippleSpeed = 2.0;
    float phase = mod(uTime * rippleSpeed, maxRippleRadius);
    
    float ripple = sin((dist - phase) * 10.0) * exp(-dist * 3.0);
    vec2 displacedCoord = vec2(vUV.x, vUV.y + ripple * sin(uTime));
    gl_FragColor = texture2D(uTex, displacedCoord);
}
