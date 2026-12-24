#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main() {
    vec2 uv = vUV;
    float t = uTime * 0.1;
    vec3 rainbowColor = rainbow(uv.x + t);
    vec4 texColor = texture2D(uTex, uv);
    gl_FragColor = mix(texColor, vec4(rainbowColor, 1.0), 0.5);
}
