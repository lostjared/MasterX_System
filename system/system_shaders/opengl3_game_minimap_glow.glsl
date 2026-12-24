#version 130
// Stylized minimap-style overlay: blue grade, grid lines, soft radial glow.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 blue = mix(vec3(0.02, 0.08, 0.18), vec3(0.45, 0.85, 1.2), lum);
    vec2 g = abs(fract(vUV * vec2(20.0, 12.0)) - 0.5);
    float grid = smoothstep(0.48, 0.5, max(g.x, g.y));
    float ping = 0.5 + 0.5 * sin(uTime * 2.0 - length(vUV - 0.5) * 18.0);
    blue += vec3(0.1, 0.3, 0.5) * grid;
    blue += vec3(0.1, 0.4, 0.6) * pow(ping, 4.0) * 0.4;
    gl_FragColor = vec4(blue, 1.0);
}
