#version 130
// Vertical pixel-sort style glitch: bright bands smear downward in time.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main(void) {
    float colId = floor(vUV.x * uResolution.x / 3.0);
    float trig = hash(colId + floor(uTime * 1.5));
    vec2 uv = vUV;
    if (trig > 0.85) {
        float drag = fract(vUV.y + uTime * 0.6) * 0.25;
        uv.y = clamp(vUV.y - drag, 0.0, 1.0);
    }
    vec3 c = texture2D(uTex, uv).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    c += vec3(0.3, 0.0, 0.4) * (trig > 0.85 ? lum : 0.0) * 0.4;
    gl_FragColor = vec4(c, 1.0);
}
