#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

vec2 rotateUV(vec2 uv, float angle) {
    float s = sin(angle);
    float c = cos(angle);
    uv -= 0.5;
    uv = mat2(c, -s, s, c) * uv;
    uv += 0.5;
    return uv;
}

vec2 reflectUV(vec2 uv, float segments) {
    float angle = atan(uv.y - 0.5, uv.x - 0.5);
    float radius = length(uv - vec2(0.5));
    float segmentAngle = 2.0 * 3.14159265359 / segments;
    angle = mod(angle, segmentAngle);
    angle = abs(angle - segmentAngle * 0.5);
    return vec2(cos(angle), sin(angle)) * radius + 0.5;
}

vec2 fractalZoom(vec2 uv, float zoom, float time) {
    for (int i = 0; i < 5; i++) {
        uv = abs(uv * zoom) - 0.5;
        uv = rotateUV(uv, time * 0.1);
    }
    return uv;
}

void main() {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
vec4 originalTexture = texture2D(uTex, vUV);
    vec2 kaleidoUV = reflectUV(uv, 6.0);
    float zoom = 1.5 + 0.5 * sin(uTime * 0.5);
    kaleidoUV = fractalZoom(kaleidoUV, zoom, uTime);
    kaleidoUV = rotateUV(kaleidoUV, uTime * 0.2);
    vec4 kaleidoColor = texture2D(uTex, kaleidoUV);
    float blendFactor = 0.6;
    vec4 blendedColor = mix(kaleidoColor, originalTexture, blendFactor);

    blendedColor.rgb *= 0.5 + 0.5 * sin(kaleidoUV.xyx + uTime);

    gl_FragColor = sin(blendedColor * pingPong(uTime, 10.0));
    vec4 t = texture2D(uTex, vUV);
    gl_FragColor = gl_FragColor * t * 0.8;
    gl_FragColor = sin(gl_FragColor * pingPong(uTime, 15.0));
    gl_FragColor.a = 1.0;
}
