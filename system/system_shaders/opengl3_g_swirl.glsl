#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float ripple(vec2 pos, float time, float speed, float frequency) {
    float aspectRatio = uResolution.x / uResolution.y;
    pos.x *= aspectRatio;
    float d = distance(pos, vec2(0.5 * aspectRatio, 0.5));
    return sin(d * frequency - time * speed) * exp(-d * 3.0);
}

vec3 psychedelicColors(float value) {
    return 0.5 + 0.5 * cos(6.2831 * vec3(0.0, 0.33, 0.66) + value);
}

void main(void) {
    vec2 pos = vUV - 0.5;
    pos.y *= uResolution.y / uResolution.x;
    float rippleDist = ripple(pos, uTime, 0.4, 10.0);
    vec2 distortedPos = pos + 0.05 * vec2(cos(rippleDist * 3.0), sin(rippleDist * 2.0));
    distortedPos += 0.1 * vec2(sin(uTime * 0.8), cos(uTime * 0.8));
    vec4 texColor = texture2D(uTex, distortedPos + 0.5);
    vec3 colorCycle = psychedelicColors(uTime + rippleDist);
    gl_FragColor = vec4(texColor.rgb * colorCycle, texColor.a);
}

