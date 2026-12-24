#version 130
// Gem spider — faint radial spider-web overlay.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float a = atan(p.y, p.x);
    float r = length(p);
    float spoke = abs(sin(a * 6.0));
    float ring = abs(sin(r * 24.0));
    float web = max(smoothstep(0.88, 1.0, 1.0 - spoke), smoothstep(0.88, 1.0, 1.0 - ring));
    gl_FragColor = vec4(c - vec3(web) * 0.45, 1.0);
}
