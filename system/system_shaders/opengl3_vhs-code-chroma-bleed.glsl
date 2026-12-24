#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 30.0);
    float line = floor(uv.y * max(uResolution.y, 1.0));
    float lineDrift = (hash21(vec2(line, frame)) - 0.5) * 0.002;
    float weave = sin(uv.y * 210.0 + uTime * 3.5) * 0.0015;
    uv.x += lineDrift + weave;

    vec2 chromaOffset = vec2(0.005 + 0.002 * sin(uTime * 0.7), 0.0);
    vec3 center = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    vec3 left = texture2D(uTex, clamp(uv - chromaOffset, 0.0, 1.0)).rgb;
    vec3 right = texture2D(uTex, clamp(uv + chromaOffset, 0.0, 1.0)).rgb;

    float luma = dot(center, vec3(0.299, 0.587, 0.114));
    float redChroma = right.r - dot(right, vec3(0.299, 0.587, 0.114));
    float blueChroma = left.b - dot(left, vec3(0.299, 0.587, 0.114));
    vec3 image = vec3(luma + redChroma, luma - 0.35 * redChroma - 0.25 * blueChroma,
                      luma + blueChroma);

    vec3 echoColor = texture2D(uTex, clamp(uv - vec2(0.012, 0.0), 0.0, 1.0)).rgb;
    image = mix(image, echoColor, 0.08);
    float noise = hash21(gl_FragCoord.xy + frame * 9.0) - 0.5;
    image += noise * 0.025;
    image *= 0.96 + 0.04 * sin(uv.y * uResolution.y * 3.14159265);

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
