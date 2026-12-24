#version 130
// Matrix-style green rain code overlay on top of the source.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 src = texture2D(uTex, vUV).rgb;
    float lum = dot(src, vec3(0.299, 0.587, 0.114));

    float colW = 12.0;
    float rowH = 14.0;
    float colId = floor(vUV.x * uResolution.x / colW);
    float speed = 0.4 + hash(vec2(colId, 1.0)) * 1.6;
    float yPos = fract(vUV.y + uTime * speed * 0.15 + hash(vec2(colId, 7.0)));
    float row = floor(yPos * uResolution.y / rowH);
    float ch = hash(vec2(colId, row + floor(uTime * 8.0)));
    float head = smoothstep(0.0, 0.05, yPos) * smoothstep(0.20, 0.0, yPos);
    float tail = smoothstep(0.6, 0.0, yPos);
    float gly = step(0.5, ch);
    float bright = max(head * 1.4, tail * 0.6) * gly;
    vec3 green = vec3(0.1, 1.0, 0.25) * bright;
    gl_FragColor = vec4(src * 0.45 + green, 1.0);
}
