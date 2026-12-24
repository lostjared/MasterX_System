#version 130
// Frac neon — neon-edge highlights via Sobel, low intensity.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float lum(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 ts = 1.0 / uResolution;
    float gx = lum(texture2D(uTex, vUV + vec2( ts.x, 0)).rgb)
             - lum(texture2D(uTex, vUV + vec2(-ts.x, 0)).rgb);
    float gy = lum(texture2D(uTex, vUV + vec2(0,  ts.y)).rgb)
             - lum(texture2D(uTex, vUV + vec2(0, -ts.y)).rgb);
    float e = clamp(length(vec2(gx, gy)) * 6.0, 0.0, 1.0);
    vec3 neon = mix(vec3(1.0, 0.20, 0.85), vec3(0.20, 0.85, 1.0),
                    0.5 + 0.5 * sin(uTime * 0.8));
    gl_FragColor = vec4(c + neon * e * 1.20, 1.0);
}
