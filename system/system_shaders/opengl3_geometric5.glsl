#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 pos = uv - center;
    pos *= 2.0;
    float angle = uTime;
    float cosA = cos(angle);
    float sinA = sin(angle);
    mat2 rot = mat2(cosA, -sinA, sinA, cosA);
    pos = rot * pos;
    float depth = mod(pos.x + pos.y, 0.5) - 0.25;
    float height = sin(depth * 3.14159) * 0.25; // Sin wave for a wavy effect
    vec3 baseColor = vec3(0.5 + 0.5 * sin(uTime), 0.5 + 0.5 * sin(uTime + 2.0), 0.5 + 0.5 * sin(uTime + 4.0));
    float light = 0.5 + 0.5 * sin(depth * 3.14159 + uTime);
    vec3 color3D = height * light * baseColor;
    color3D = sin(color3D * uTime);
    vec4 texColor = texture2D(uTex, uv);
    gl_FragColor = mix(texColor, vec4(color3D, 1.0), 0.3);
}
