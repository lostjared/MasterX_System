#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash11(float p) {
    return fract(sin(p * 91.3458) * 47453.5453);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 20.0);
    float broadWarp = sin(uv.y * 13.0 + uTime * 1.7) * 0.006;
    broadWarp += sin(uv.y * 47.0 - uTime * 3.1) * 0.0025;

    float creaseCenter = fract(uTime * 0.09 + 0.2);
    float creaseDistance = abs(uv.y - creaseCenter);
    float crease = exp(-creaseDistance * 95.0);
    float creaseDirection = hash11(frame) * 2.0 - 1.0;
    uv.x += broadWarp + crease * creaseDirection * 0.055;
    uv.y += sin(uv.x * 31.0 + uTime) * crease * 0.006;
    uv = clamp(uv, 0.002, 0.998);

    float separation = 0.0015 + crease * 0.004;
    vec3 image;
    image.r = texture2D(uTex, uv + vec2(separation, 0.0)).r;
    image.g = texture2D(uTex, uv).g;
    image.b = texture2D(uTex, uv - vec2(separation, 0.0)).b;

    float scan = sin(uv.y * max(uResolution.y, 1.0) * 3.14159265);
    float wrinkleShade = 1.0 - crease * (0.18 + 0.12 * scan);
    image *= wrinkleShade * (0.96 + scan * 0.035);
    image += (hash11(gl_FragCoord.x + frame * 19.0 + gl_FragCoord.y) - 0.5) * 0.03;

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
