#version 130
// Lost-signal radio static: heavy noise, occasional roll bar, mono mix.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float n = hash(gl_FragCoord.xy + uTime * 60.0);
    float bar = smoothstep(0.04, 0.0, abs(fract(vUV.y - uTime * 0.3) - 0.5));
    vec3 mono = vec3(lum * 0.5 + n * 0.6);
    mono += bar * 0.4;
    gl_FragColor = vec4(mono, 1.0);
}
