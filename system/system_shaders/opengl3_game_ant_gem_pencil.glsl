#version 130
// Gem pencil — light pencil-sketch hatching overlay, low intensity.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec2 px = vUV * uResolution;
    float h1 = sin((px.x + px.y) * 0.6);
    float h2 = sin((px.x - px.y) * 0.6);
    float hatch = (smoothstep(0.5, 0.0, lum) * smoothstep(0.0, 0.4, h1)
                 + smoothstep(0.7, 0.2, lum) * smoothstep(0.0, 0.4, h2));
    gl_FragColor = vec4(c * (1.0 - hatch * 0.55), 1.0);
}
