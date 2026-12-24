#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV * 2.0 - 1.0;
    uv *= uResolution.y / uResolution.x;
    vec2 center = vec2(0.0, 0.0);
    vec2 offset = uv - center;
    float dist = length(offset);
    float angle = atan(offset.y, offset.x);

    float ripple = sin(dist * 30.0 - uTime * 10.0) * 0.05;
    float spiral = sin(angle * 5.0 + uTime) * 0.05;
    float wave = sin(uv.x * 10.0 + uTime) * 0.03;

    vec2 warpedUV = uv + normalize(offset) * ripple;
    warpedUV += vec2(cos(angle), sin(angle)) * spiral;
    warpedUV.y += wave;

    vec4 texColor = texture2D(uTex, warpedUV * 0.5 + 0.5);
    float shimmer = sin(dist * 10.0 + uTime * 5.0) * 0.1 + 0.9;
    vec3 finalColor = texColor.rgb * shimmer;

    gl_FragColor = vec4(finalColor, texColor.a);
}

