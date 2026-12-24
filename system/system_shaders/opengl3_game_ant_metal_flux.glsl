#version 130
// Metal flux — flowing horizontal flux lines, very low contrast.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float flux = sin(vUV.y * 80.0 + sin(vUV.x * 4.0 + uTime * 0.6) * 2.0);
    flux = smoothstep(0.6, 1.0, flux) * 0.32;
    gl_FragColor = vec4(c + vec3(0.5, 0.85, 1.10) * flux, 1.0);
}
