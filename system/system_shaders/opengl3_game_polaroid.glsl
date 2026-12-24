#version 130
// Polaroid look - lifted blacks, faded highlights, warm cast.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    c = c * 0.85 + 0.10;
    c *= vec3(1.06, 1.00, 0.92);
    c = mix(c, vec3(dot(c, vec3(0.3, 0.6, 0.1))), 0.10);
    vec2 v = vUV - 0.5;
    c *= mix(0.85, 1.0, smoothstep(0.5, 0.0, dot(v, v)));
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
