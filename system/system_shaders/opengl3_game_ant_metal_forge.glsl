#version 130
// Metal forge — heated forge tint with slow ember pulse on bright pixels.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 forge = c * vec3(1.20, 0.92, 0.78);
    float pulse = 0.5 + 0.5 * sin(uTime * 0.9);
    float hot = smoothstep(0.40, 0.95, lum) * pulse;
    forge += vec3(1.0, 0.40, 0.10) * hot * 0.65;
    gl_FragColor = vec4(forge, 1.0);
}
