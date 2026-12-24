#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

float noise(vec2 pos) {
    vec2 i = floor(pos);
    vec2 f = fract(pos);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(rand(i + vec2(0.0, 0.0)), rand(i + vec2(1.0, 0.0)), u.x),
               mix(rand(i + vec2(0.0, 1.0)), rand(i + vec2(1.0, 1.0)), u.x), u.y);
}

void main(void) {
    vec2 uv = vUV;
    float glitchStrength = 0.01;
    float timeNoise = noise(uv * 10.0 + uTime * 0.5);
    uv.x += (rand(uv + uTime) - 0.5) * glitchStrength;
    uv.y += (rand(uv + uTime * 1.5) - 0.5) * glitchStrength;
    vec4 texColor = texture2D(uTex, uv);
    vec4 colorShift = vec4(texColor.r, texColor.g * 0.5 + 0.5 * timeNoise, texColor.b * 0.5 + 0.5 * (1.0 - timeNoise), texColor.a);
    float glitchNoise = rand(uv + uTime);
    vec4 glitchColor = vec4(vec3(sin(glitchNoise * uTime)), 1.0) * glitchStrength ;
    gl_FragColor = mix(colorShift, glitchColor, glitchStrength * glitchNoise);
    gl_FragColor = sin(gl_FragColor * uTime);
    gl_FragColor.a = 1.0;
}
