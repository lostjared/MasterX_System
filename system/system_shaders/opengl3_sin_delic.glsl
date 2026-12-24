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

void main(void) {
    vec2 uv = vUV;
    uv.x += sin(uv.y * 10.0 + uTime) * 0.1;
    uv.y += cos(uv.x * 10.0 + uTime) * 0.1;
    float modFactor = pingPong(uTime * 0.5, 1.0);
    vec4 texColor = texture2D(uTex, uv);
    vec3 psychedelicColor = vec3(
        texColor.r * sin(uTime + uv.y * 10.0),
        texColor.g * cos(uTime + uv.x * 10.0),
        texColor.b * sin(uTime + uv.y * 5.0)
    );
    psychedelicColor = mix(texColor.rgb, psychedelicColor, modFactor);
    float time_t =  pingPong(uTime, 10.0) + 2.0;
    gl_FragColor = vec4(sin(psychedelicColor * time_t), texColor.a);
}

