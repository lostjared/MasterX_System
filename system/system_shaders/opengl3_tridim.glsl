#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float t = mod(uTime, 10.0);
    float scale = pow(1.1, t);

    vec2 centeredTC = (vUV - 0.5) * scale + 0.5;
    
    float xDistort = cos(centeredTC.y * 10.0 + uTime) * 0.1 / scale;
    float yDistort = sin(centeredTC.x * 10.0 + uTime) * 0.1 / scale;
    float tanDistortX = tan(centeredTC.x * 5.0 + uTime) * 0.05 / scale;
    float tanDistortY = tan(centeredTC.y * 5.0 + uTime) * 0.05 / scale;

    vec2 distortedTC = centeredTC + vec2(xDistort + tanDistortX, yDistort + tanDistortY);
    distortedTC = fract(distortedTC);

    gl_FragColor = texture2D(uTex, distortedTC);
}
