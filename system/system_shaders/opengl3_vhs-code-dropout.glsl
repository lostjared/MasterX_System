#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    p = fract(p * vec2(443.897, 441.423));
    p += dot(p, p + 19.19);
    return fract(p.x * p.y);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 24.0);
    float line = floor(uv.y * max(uResolution.y, 1.0));
    float block = floor(uv.x * 28.0);
    float segmentNoise = hash21(vec2(block + frame * 0.17, line));
    float damagedLine = step(0.965, hash21(vec2(line, floor(frame * 0.5))));
    float dropout = damagedLine * step(0.42, segmentNoise);

    float lineShift = (hash21(vec2(line, frame)) - 0.5) * damagedLine * 0.075;
    uv.x += lineShift + sin(uv.y * 190.0 + uTime * 2.7) * 0.0012;
    uv = clamp(uv, 0.001, 0.999);

    vec3 image = texture2D(uTex, uv).rgb;
    vec3 separated;
    separated.r = texture2D(uTex, uv + vec2(0.0025, 0.0)).r;
    separated.g = image.g;
    separated.b = texture2D(uTex, uv - vec2(0.003, 0.0)).b;
    image = mix(image, separated, 0.65);

    float grain = hash21(gl_FragCoord.xy + frame * 13.0) - 0.5;
    vec3 dropoutColor = vec3(0.62 + grain * 0.7);
    image = mix(image, dropoutColor, dropout * 0.78);
    image += grain * 0.035;
    image *= 0.96 + 0.04 * sin(line * 3.14159265);

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
