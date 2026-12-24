#version 130
// Metal pulse — global rhythmic brightness pulse, gentle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float pulse = 1.0 + 0.22 * sin(uTime * 1.6);
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    float hi = smoothstep(0.4, 0.95, lum);
    gl_FragColor = vec4(c * pulse + vec3(0.95, 0.95, 1.0) * hi * 0.40 * pulse, 1.0);
}
