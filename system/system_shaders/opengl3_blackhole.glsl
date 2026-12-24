#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv *= uResolution.x / uResolution.y;
    float dist = length(uv);
    float timeEffect = mod(uTime * 0.1, 3.0);
    float pullIntensity = pow(dist, 1.0 + 4.0 * timeEffect);
    vec2 pulledUV = uv * pullIntensity;
    pulledUV = (pulledUV / (uResolution.x / uResolution.y)) * 0.5 + 0.5;
    vec4 texColor = texture2D(uTex, sin(pulledUV * timeEffect));
    gl_FragColor = vec4(texColor.rgb, 1.0);
}
