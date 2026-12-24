#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
void main(void) {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 pos = uv - center;
    float r = length(pos);
    float angle = atan(pos.y, pos.x);
    float numSegments = 6.0;
    float segmentAngle = 2.0 * 3.14159 / numSegments;
    angle = mod(angle, segmentAngle);
    angle = abs(angle - segmentAngle / 2.0);
    pos.x = r * cos(angle);
    pos.y = r * sin(angle);
    float rotationSpeed = uTime * 0.3;
    float cosA = cos(rotationSpeed);
    float sinA = sin(rotationSpeed);
    mat2 rot = mat2(cosA, -sinA, sinA, cosA);
    pos = rot * sin(pos * uTime);
    vec4 texColor = texture2D(uTex, pos + center);
    gl_FragColor = mix(texture2D(uTex, vUV), texColor, 0.5);
}
