#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 normCoord = gl_FragCoord.xy / uResolution.xy;
    float distortionStrength = 0.2;
    float noiseFactor = sin(normCoord.x * 10.0 + uTime) * cos(normCoord.y * 10.0 + uTime);
        vec2 distortedCoord = normCoord + distortionStrength * vec2(noiseFactor, noiseFactor);

    distortedCoord = clamp(distortedCoord, 0.0, 1.0);
    gl_FragColor = texture2D(uTex, distortedCoord);
}
