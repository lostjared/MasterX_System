#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV;

    float trailStrength = 0.05;
    float strobeSpeed = sin(uTime * 10.0);

    vec2 trailOffsetR = vec2(trailStrength * strobeSpeed, 0.0);
    vec2 trailOffsetG = vec2(-trailStrength * strobeSpeed, trailStrength * strobeSpeed);
    vec2 trailOffsetB = vec2(0.0, -trailStrength * strobeSpeed);

    vec3 rgbTrail = vec3(
        texture2D(uTex, uv + trailOffsetR).r,
        texture2D(uTex, uv + trailOffsetG).g,
        texture2D(uTex, uv + trailOffsetB).b
    );

    float strobe = 0.5 + 0.5 * sin(uTime * 20.0);
    vec3 baseColor = texture2D(uTex, uv).rgb;

    gl_FragColor = vec4(mix(baseColor, rgbTrail, strobe), 1.0);
}

