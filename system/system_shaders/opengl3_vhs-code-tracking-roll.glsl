#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 24.0);
    float scanY = uv.y * max(uResolution.y, 1.0);

    float rollCenter = fract(uTime * 0.13);
    float rollDistance = abs(fract(uv.y - rollCenter + 0.5) - 0.5);
    float rollBand = 1.0 - smoothstep(0.015, 0.09, rollDistance);
    float lineNoise = hash21(vec2(floor(scanY), frame));
    float wobble = sin(scanY * 0.11 + uTime * 7.0) * 0.0015;

    uv.x += wobble + rollBand * (lineNoise - 0.5) * 0.085;
    uv.y = fract(uv.y + (hash21(vec2(frame, 8.0)) - 0.5) * 0.004);
    uv = clamp(uv, 0.001, 0.999);

    vec3 image;
    image.r = texture2D(uTex, uv + vec2(0.0025, 0.0)).r;
    image.g = texture2D(uTex, uv).g;
    image.b = texture2D(uTex, uv - vec2(0.0035, 0.0)).b;

    float snow = hash21(vec2(gl_FragCoord.xy) + frame * 17.0) - 0.5;
    image += snow * (0.035 + rollBand * 0.18);
    image *= 0.94 + 0.06 * sin(scanY * 3.14159265);
    image *= 1.0 - rollBand * 0.22;

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
