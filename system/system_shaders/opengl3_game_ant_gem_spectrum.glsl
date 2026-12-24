#version 130
// Gem spectrum — drifting hue spectrum tint over the frame.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float h = vUV.x + uTime * 0.04;
    vec3 spec = 0.5 + 0.5 * cos(6.28318 * (h + vec3(0.0, 0.33, 0.67)));
    gl_FragColor = vec4(mix(c, c * (0.5 + 1.0 * spec), 0.55), 1.0);
}
