#version 130
// Pixel pickup: temporary chunky sparkle overlay for collecting items.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash(vec2 p) { return fract(sin(dot(p, vec2(13.13, 171.7))) * 43758.5453); }

void main(void) {
    vec2 blocks = vec2(96.0, 54.0);
    vec2 b = floor(vUV * blocks);
    vec2 uv = (b + 0.5) / blocks;
    vec3 c = texture2D(uTex, uv).rgb;
    float sparkle = step(0.975, hash(b + floor(uTime * 18.0)));
    float pulse = 0.5 + 0.5 * sin(uTime * 8.0 + hash(b) * 6.283185);
    vec3 gold = vec3(1.0, 0.78, 0.18);
    c = mix(texture2D(uTex, vUV).rgb, c, 0.35);
    c += gold * sparkle * pulse;
    gl_FragColor = vec4(c, 1.0);
}
