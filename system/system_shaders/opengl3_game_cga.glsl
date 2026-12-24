#version 130
// CGA cyan/magenta/white palette - DOS era vibe.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 p0 = vec3(0.0, 0.0, 0.0);
    vec3 p1 = vec3(0.0, 1.0, 1.0);
    vec3 p2 = vec3(1.0, 0.0, 1.0);
    vec3 p3 = vec3(1.0, 1.0, 1.0);
    vec3 q;
    if (lum < 0.25)      q = p0;
    else if (lum < 0.5)  q = p1;
    else if (lum < 0.75) q = p2;
    else                 q = p3;
    gl_FragColor = vec4(q, 1.0);
}
