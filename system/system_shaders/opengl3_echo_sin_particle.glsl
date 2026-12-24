#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

vec2 hash(vec2 p) {
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return -1.0 + 2.0 * fract(sin(p) * 43758.5453123);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(
        mix(dot(hash(i + vec2(0.0, 0.0)), f - vec2(0.0, 0.0)), dot(hash(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0)), u.x),
        mix(dot(hash(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0)), dot(hash(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0)), u.x),
        u.y);
}

void main() {
    vec2 uv = gl_FragCoord.xy / uResolution.xy;
    vec3 col = vec3(0.0);

    float numParticles = 50.0;
    for (float i = 0.0; i < numParticles; i += 1.0) {
        float t = uTime * 0.1 + i * 6.28 / numParticles;
        vec2 pos = vec2(sin(t + noise(vec2(i, t)) * 10.0), cos(t + noise(vec2(i, t)) * 10.0)) * 0.3 + 0.5;
        float d = length(uv - pos);
        col += vec3(0.1, 0.5, 0.8) * (1.0 - d) * exp(-d * 10.0);
    }

    gl_FragColor = vec4(col, 1.0);
    gl_FragColor = mix(texture2D(uTex, vUV), gl_FragColor, 0.5);

    vec4 color2 = texture2D(uTex, vUV / 2);
    vec4 color3 = texture2D(uTex, vUV / 4);
    vec4 color4 = texture2D(uTex, vUV / 8);
    gl_FragColor = (gl_FragColor * 0.4) + (color2 * 0.4) + (color3 * 0.4) + (color4 * 0.4);

    float time_t = pingPong(uTime, 10.0) + 2.0;
    gl_FragColor = sin(gl_FragColor * time_t);
    gl_FragColor.a = 1.0;
}
