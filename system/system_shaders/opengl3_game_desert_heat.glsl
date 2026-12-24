#version 130
// Hot desert/lava grade with shimmering heat at the bottom of the frame.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float heat = (1.0 - vUV.y) * 0.012;
    uv.x += sin(uv.y * 28.0 + uTime * 2.0) * heat;
    vec3 c = texture2D(uTex, uv).rgb;
    c *= vec3(1.10, 0.96, 0.78);
    c = (c - 0.5) * 1.06 + 0.5;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
