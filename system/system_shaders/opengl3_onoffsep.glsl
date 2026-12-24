#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
    vec2 uv = vUV;

    float lineWidth = 0.01 + 0.005 * sin(uTime * 2.0);
    float splitOffset = 0.05 * sin(uTime * 1.5);
    float linePosition = abs(fract(uv.y * 10.0 + uTime) - 0.5);
    float frameSep = mod(floor(uv.x * 5.0) + floor(uv.y * 5.0), 2.0);

    vec2 displacedUV = uv;
    if (frameSep == 0.0) {
        displacedUV.x += splitOffset;
    } else {
        displacedUV.x -= splitOffset;
    }

    vec4 texColor = texture2D(uTex, displacedUV);

    if (linePosition < lineWidth) {
        texColor.rgb += vec3(1.0, 0.0, 0.0) * abs(sin(uTime)); // Highlight lines in red
    }

    gl_FragColor = texColor;
}

