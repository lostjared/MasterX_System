#version 130
// Cel-shaded anime look: posterized luminance + soft edge darkening.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;

    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float steps = 5.0;
    float bin = floor(lum * steps) / steps + 0.5 / steps;
    vec3 quant = c * (bin / max(lum, 0.001));

    float gx = dot(texture2D(uTex, vUV + vec2(px.x, 0.0)).rgb - texture2D(uTex, vUV - vec2(px.x, 0.0)).rgb, vec3(0.333));
    float gy = dot(texture2D(uTex, vUV + vec2(0.0, px.y)).rgb - texture2D(uTex, vUV - vec2(0.0, px.y)).rgb, vec3(0.333));
    float edge = 1.0 - smoothstep(0.05, 0.18, sqrt(gx*gx + gy*gy));
    gl_FragColor = vec4(quant * edge, 1.0);
}
