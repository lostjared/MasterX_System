#version 130
// Metal chrome — cool desaturated chrome look with rim brighten.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 chrome = mix(vec3(lum), c, 0.30) * vec3(0.93, 0.99, 1.14);
    vec2 p = vUV - 0.5;
    float rim = smoothstep(0.20, 0.65, length(p));
    chrome += vec3(0.20, 0.25, 0.35) * rim;
    gl_FragColor = vec4(chrome, 1.0);
}
