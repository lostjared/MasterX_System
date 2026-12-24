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

float radialPattern(vec2 uv, float rings, float spokes) {
    vec2 centered_uv = uv - 0.5;
    float r = length(centered_uv);
    float circle = smoothstep(0.02, 0.03, sin(rings * r * 6.28 + uTime * 0.5));
    float angle = atan(centered_uv.y, centered_uv.x);
    float spoke = smoothstep(0.02, 0.03, sin(spokes * angle * 0.5 + uTime * 0.2));
    return circle + spoke;
}

vec2 warpTextureCoords(vec2 uv, float webPattern) {
    float pingPongOffset = pingPong(uTime * 0.2, 0.5);
    vec2 warpFactor = vec2(1.0 + webPattern * 0.1, 1.0 - webPattern * 0.1);
    vec2 warpedUV = uv * warpFactor;
    warpedUV += 0.02 * vec2(sin(uv.y * 10.0 + pingPongOffset), cos(uv.x * 10.0 + pingPongOffset));
    return warpedUV;
}

void main(void) {
    vec2 uv = gl_FragCoord.xy / uResolution.xy;
    float web = radialPattern(uv, 10.0, 12.0);
    vec2 warpedTC = warpTextureCoords(vUV, web);
    vec4 textureColor = texture2D(uTex, warpedTC);
    gl_FragColor = textureColor * vec4(1.0, 1.0, 1.0, 1.0) * (0.5 + web * 0.5);
}
