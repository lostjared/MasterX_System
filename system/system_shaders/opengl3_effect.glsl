#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}
void main(void) {
    vec2 uv = vUV;
    vec2 warp = uv + vec2(
        sin(uv.y * 10.0 + uTime) * 0.1,
        sin(uv.x * 10.0 + uTime) * 0.1
    );
    vec3 colorShift = vec3(
        0.5 * sin(uTime * 0.5) + 0.5,
        0.5 * sin(uTime * 0.7 + 2.0) + 0.5,
        0.5 * sin(uTime * 0.3 + 4.0) + 0.5
    );
    float feedback = rand(uv + uTime);
    vec2 feedbackUv = warp;/// + feedback * 0.01;
    vec4 texColor = texture2D(uTex, feedbackUv);
    vec3 finalColor = texColor.rgb + colorShift;
    gl_FragColor = sin(vec4(finalColor, texColor.a) * (uTime * 0.5));
    gl_FragColor.a = 1.0;
}
