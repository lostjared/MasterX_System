#version 130
uniform float uTime;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = gl_FragCoord.xy / uResolution.xy;
    vec2 reflectedUV = vec2(1.0 - uv.x, uv.y);
    float noise = sin(reflectedUV.y * 50.0 + uTime * 5.0) * 0.01;
    float distortionX = noise;
    float distortionY = cos(reflectedUV.x * 50.0 + uTime * 5.0) * 0.01;
    vec2 distortion = vec2(distortionX, distortionY);
    float r = texture2D(uTex, reflectedUV + distortion * 1.2).r;
    float g = texture2D(uTex, reflectedUV + distortion * 0.8).g;
    float b = texture2D(uTex, reflectedUV + distortion * 0.4).b;
    gl_FragColor = vec4(r, g, b, 1.0);
}
