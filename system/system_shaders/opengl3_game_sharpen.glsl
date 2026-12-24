#version 130
// Crispness boost via 5-tap unsharp mask. Great for upscaled retro content.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c  = texture2D(uTex, vUV).rgb;
    vec3 n  = texture2D(uTex, vUV + vec2(0.0,  px.y)).rgb;
    vec3 s  = texture2D(uTex, vUV + vec2(0.0, -px.y)).rgb;
    vec3 e  = texture2D(uTex, vUV + vec2( px.x, 0.0)).rgb;
    vec3 w  = texture2D(uTex, vUV + vec2(-px.x, 0.0)).rgb;
    vec3 sharp = c * 5.0 - (n + s + e + w);
    vec3 outc = mix(c, sharp, 0.35);
    gl_FragColor = vec4(clamp(outc, 0.0, 1.0), 1.0);
}
