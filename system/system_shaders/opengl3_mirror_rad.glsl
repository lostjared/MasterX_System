#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float pingPong(float t, float l) {
    return abs(mod(t, 2.0 * l) - l);
}

void main() {
    vec2 uv = vUV;
    float stretch = 1.0 + pingPong(uTime, 2.0) * 0.5;

    if (uv.x < 0.5) {
        uv.x = 0.5 - (0.5 - uv.x) * stretch;
        uv.x = 1.0 - uv.x;
    } else {
        uv.x = 0.5 + (uv.x - 0.5) * stretch;
    }

    float radius = 1.0;
    vec2 center = vec2(0.5, 0.5) * uResolution;
    vec2 texCoord = uv * uResolution;
    vec2 delta = texCoord - center;
    float dist = length(delta);
    float maxRadius = min(uResolution.x, uResolution.y) * radius;

    if (dist < maxRadius) {
        float scaleFactor = pingPong(uTime, 8.0) * (1.0 - pow(dist / maxRadius, 2.0));
        vec2 direction = normalize(delta);
        texCoord += direction * scaleFactor * 50.0;
    }

    uv = texCoord / uResolution;
    gl_FragColor = texture2D(uTex, uv);
}
