#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    float dist = length(uv);
    float angle = atan(uv.y, uv.x);
    float centerSize = 0.5 + 0.4 * sin(uTime * 3.0);
    float bloomEffect = sin(uTime + dist * 6.0) * 0.5 + 0.5;

    vec2 centerUV = uv * mix(1.0, bloomEffect, 0.3);
    vec2 outerUV = uv * (1.0 + 0.5 * (1.0 - dist));

    centerUV = centerUV * 0.5 + 0.5;
    outerUV = outerUV * 0.5 + 0.5;

    vec4 centerColor = texture2D(uTex, centerUV);
    vec4 outerColor = texture2D(uTex, outerUV);

    float mixFactor = smoothstep(centerSize - 0.1, centerSize, dist);
    gl_FragColor = mix(centerColor, outerColor, mixFactor);
    gl_FragColor = mix(gl_FragColor, texture2D(uTex, vUV), 0.5);
}
