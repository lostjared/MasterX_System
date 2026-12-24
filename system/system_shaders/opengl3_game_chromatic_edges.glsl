#version 130
// Lens chromatic aberration that grows toward the edges of the frame.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 v = vUV - 0.5;
    float r2 = dot(v, v);
    float k = r2 * 0.04;
    vec2 dir = v;
    float cr = texture2D(uTex, vUV + dir * k * 1.0).r;
    float cg = texture2D(uTex, vUV                 ).g;
    float cb = texture2D(uTex, vUV - dir * k * 1.0).b;
    gl_FragColor = vec4(cr, cg, cb, 1.0);
}
