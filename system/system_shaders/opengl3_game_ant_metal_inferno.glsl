#version 130
// Metal inferno — orange/red gradient lift bottom to top, gentle flicker.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float fl = 0.85 + 0.15 * sin(uTime * 6.0);
    float bot = smoothstep(0.65, 0.0, vUV.y) * fl;
    vec3 inferno = vec3(1.0, 0.35, 0.10);
    gl_FragColor = vec4(c + inferno * bot * 0.65, 1.0);
}
