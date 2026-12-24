#version 130
// Clean modern scanlines for HD displays. No curvature, no gl_FragColor shift.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float line = mod(gl_FragCoord.y, 2.0);
    float dim = line < 1.0 ? 1.0 : 0.85;
    gl_FragColor = vec4(c * dim, 1.0);
}
