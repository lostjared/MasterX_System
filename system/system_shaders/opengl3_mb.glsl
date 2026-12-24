#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
    vec2 uv = vUV * 2.0 - 1.0;
    uv *= uResolution.y / uResolution.x;

    vec2 center = vec2(0.0, 0.0);
    vec2 offset = uv - center;
    float dist = length(offset);
    float angle = atan(offset.y, offset.x);

    float pulse = sin(uTime * 2.0 + dist * 10.0) * 0.15;
    float spiral = sin(angle * 5.0 + uTime * 2.0) * 0.15;
    float stretch = cos(uTime * 3.0 - dist * 15.0) * 0.2;

    vec2 spiralOffset = vec2(cos(angle), sin(angle)) * spiral;
    vec2 stretchOffset = normalize(offset) * (pulse + stretch);
    vec2 morphUV = uv + spiralOffset + stretchOffset;

    vec4 texColor = texture2D(uTex, morphUV * 0.5 + 0.5);

    vec3 blended = vec3(0.0);
    float weight = 0.0;

    for (float x = -2.0; x <= 2.0; x++) {
        for (float y = -2.0; y <= 2.0; y++) {
            vec2 sampleUV = morphUV + vec2(x, y) * 0.005;
            vec4 sampleColor = texture2D(uTex, sampleUV * 0.5 + 0.5);
            blended += sampleColor.rgb;
            weight += 1.0;
        }
    }

    blended /= weight;
    blended = mix(texColor.rgb, blended, 0.5);

    float shimmer = sin(dist * 20.0 - uTime * 5.0) * 0.1 + 1.0;
    gl_FragColor = vec4(blended * shimmer, texColor.a);
}

