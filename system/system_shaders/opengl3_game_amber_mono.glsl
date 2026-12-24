#version 130
// Amber monochrome monitor (vintage terminal).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    lum = pow(lum, 0.85);
    vec3 amber = vec3(1.0, 0.65, 0.10) * lum;
    float scan = 0.88 + 0.12 * sin(gl_FragCoord.y * 1.5);
    gl_FragColor = vec4(amber * scan, 1.0);
}
