#version 130
// Metal ember — warm flickering ember glow on dark areas.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float dark = smoothstep(0.5, 0.05, lum);
    float fl = sin(uTime * 3.0 + hash(floor(vUV * 12.0)) * 30.0) * 0.5 + 0.5;
    vec3 ember = vec3(1.0, 0.45, 0.15) * dark * fl * 0.60;
    gl_FragColor = vec4(c + ember, 1.0);
}
