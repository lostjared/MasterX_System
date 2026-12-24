#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main(void) {
    vec2 normCoord = vUV;

    float timeAdjustedFrequency = 10.0 + sin(uTime) * 5.0;
    float timeAdjustedAmplitude = 0.01 + (sin(uTime * 0.5) * 0.5 + 0.5) * 0.05;
    float zigzagFactor = abs(fract(normCoord.y * timeAdjustedFrequency) - 0.5) * 2.0;
    float xDisplacement = zigzagFactor * timeAdjustedAmplitude;
    vec2 displacedCoord = vec2(normCoord.x + xDisplacement, normCoord.y);
    displacedCoord = clamp(displacedCoord, 0.0, 1.0);

    vec4 texColor = texture2D(uTex, displacedCoord);

    float noise = rand(displacedCoord * uTime) * 0.1;
    float line = step(0.995, rand(vec2(displacedCoord.y * 100.0, uTime * 0.1)));

    texColor.rgb += noise;
    texColor.rgb = mix(texColor.rgb, vec3(0.0), line * 0.5);

    gl_FragColor = texColor;
}
