#version 130
// Underwater depth: caustic wobble, blue grade, and depth haze.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    float caustic = sin(uv.x * 38.0 + sin(uv.y * 16.0 + uTime) * 3.0 + uTime * 2.0);
    caustic += sin((uv.x + uv.y) * 29.0 - uTime * 1.5);
    uv += vec2(caustic * 0.004, sin(uv.x * 22.0 + uTime * 1.7) * 0.006);
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    float depth = smoothstep(0.0, 1.0, vUV.y);
    c = mix(c, vec3(0.02, 0.22, 0.42), 0.38 + depth * 0.25);
    c += vec3(0.1, 0.55, 0.8) * max(0.0, caustic) * 0.07;
    gl_FragColor = vec4(c, 1.0);
}
