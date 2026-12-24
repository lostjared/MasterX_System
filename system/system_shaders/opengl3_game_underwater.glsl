#version 130
// Subtle underwater wobble + cool blue-green tint + soft caustic shimmer.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV;
    uv.x += sin(uv.y * 14.0 + uTime * 1.4) * 0.004;
    uv.y += sin(uv.x * 11.0 - uTime * 1.1) * 0.004;
    vec3 c = texture2D(uTex, uv).rgb;
    c *= vec3(0.78, 1.00, 1.10);
    float caustic = 0.5 + 0.5 * sin(uv.x * 30.0 + uTime * 1.5) * sin(uv.y * 28.0 - uTime * 1.2);
    c += vec3(0.04, 0.07, 0.10) * pow(caustic, 3.0);
    vec2 v = vUV - 0.5;
    c *= mix(0.7, 1.0, smoothstep(0.7, 0.05, dot(v, v)));
    gl_FragColor = vec4(c, 1.0);
}
