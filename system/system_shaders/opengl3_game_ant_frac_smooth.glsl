#version 130
// Frac smooth — smooth radial vignette + tonemap, calm cinematic look.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = c / (c + vec3(1.0));
    c = pow(c, vec3(0.85));
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float r = length(p);
    float vign = smoothstep(0.95, 0.10, r);
    gl_FragColor = vec4(c * (0.55 + 0.55 * vign), 1.0);
}
