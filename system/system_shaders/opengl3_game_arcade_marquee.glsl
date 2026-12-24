#version 130
// Arcade marquee: scrolling rainbow light bars on top and bottom edges.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 hue(float h) {
    return clamp(abs(mod(h * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float bar = 0.06;
    float topD  = smoothstep(bar, 0.0, vUV.y);
    float botD  = smoothstep(1.0 - bar, 1.0, vUV.y);
    float mask  = max(topD, botD);
    float bulb  = step(0.5, fract(vUV.x * 28.0 + uTime * 0.6));
    vec3 marquee = hue(vUV.x * 0.7 + uTime * 0.25) * (0.6 + 0.4 * bulb);
    c = mix(c, marquee, mask * 0.85);
    gl_FragColor = vec4(c, 1.0);
}
