#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void)
{
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5);
    float distance = length(uv - center);

    float ripple = sin(10.0 * distance - uTime * 3.0);
    ripple *= sin(uTime) / distance;

    uv += (uv - center) * ripple;

    gl_FragColor = texture2D(uTex, uv);
    gl_FragColor = mix(gl_FragColor, vec4(0.0, 0.5, 1.0, 1.0), 0.2);
}
