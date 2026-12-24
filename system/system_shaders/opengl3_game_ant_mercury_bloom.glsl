#version 130
// Mercury bloom — silvery desaturation with soft luminance bloom.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 ts = 1.5 / uResolution;
    vec3 c  = texture2D(uTex, vUV).rgb;
    vec3 b  = (texture2D(uTex, vUV + vec2(ts.x, 0)).rgb + texture2D(uTex, vUV - vec2(ts.x, 0)).rgb
             + texture2D(uTex, vUV + vec2(0, ts.y)).rgb + texture2D(uTex, vUV - vec2(0, ts.y)).rgb) * 0.25;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 silver = mix(vec3(lum), c, 0.30) * vec3(0.93, 1.00, 1.12);
    silver += max(b - 0.35, 0.0) * 1.10;
    gl_FragColor = vec4(silver, 1.0);
}
