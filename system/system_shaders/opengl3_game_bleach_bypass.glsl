#version 130
// Bleach-bypass film grade (desaturated highlights, crunchy contrast).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 desat = mix(vec3(lum), c, 0.55);
    desat = (desat - 0.5) * 1.30 + 0.5;
    gl_FragColor = vec4(clamp(desat, 0.0, 1.0), 1.0);
}
