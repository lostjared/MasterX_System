#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV;
    float timeOffset = 0.05 * sin(uTime);
    vec3 redLayer = texture2D(uTex, uv + vec2(timeOffset, 0.0)).rgb;
    vec3 greenLayer = texture2D(uTex, uv).rgb;
    vec3 blueLayer = texture2D(uTex, uv - vec2(timeOffset, 0.0)).rgb;
    bool strobe = mod(floor(uTime * 2.0), 2.0) > 0.5;
    vec3 rgbStrobe = vec3(
        strobe ? redLayer.r : blueLayer.r,
        greenLayer.g,
        strobe ? blueLayer.b : redLayer.b
    );
    vec4 echoEffect = texture2D(uTex, uv + vec2(0.01 * sin(uTime), 0.01 * cos(uTime)));
    gl_FragColor = mix(vec4(rgbStrobe, 1.0), echoEffect, 0.5);
}

