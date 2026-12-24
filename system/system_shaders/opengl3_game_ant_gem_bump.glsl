#version 130
// Gem bump — fake bump-map highlight using luminance gradient.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 ts = 1.0 / uResolution;
    float l  = dot(texture2D(uTex, vUV).rgb,             vec3(0.299, 0.587, 0.114));
    float lx = dot(texture2D(uTex, vUV + vec2(ts.x, 0)).rgb, vec3(0.299, 0.587, 0.114));
    float ly = dot(texture2D(uTex, vUV + vec2(0, ts.y)).rgb, vec3(0.299, 0.587, 0.114));
    vec3 n = normalize(vec3(l - lx, l - ly, 0.5));
    vec3 ld = normalize(vec3(sin(uTime * 0.4), cos(uTime * 0.4), 0.6));
    float diff = max(dot(n, ld), 0.0);
    vec3 c = texture2D(uTex, vUV).rgb;
    gl_FragColor = vec4(c * (0.65 + 0.85 * diff), 1.0);
}
