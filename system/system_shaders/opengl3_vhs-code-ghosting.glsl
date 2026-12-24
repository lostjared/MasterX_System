#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 25.0);
    float line = floor(uv.y * max(uResolution.y, 1.0));
    uv.x += sin(uv.y * 120.0 + uTime * 2.0) * 0.0018;
    uv.x += (hash21(vec2(line, frame)) - 0.5) * 0.0015;
    uv = clamp(uv, 0.0, 1.0);

    vec3 source = texture2D(uTex, uv).rgb;
    vec3 ghostA = texture2D(uTex, clamp(uv - vec2(0.008, 0.0), 0.0, 1.0)).rgb;
    vec3 ghostB = texture2D(uTex, clamp(uv - vec2(0.018, 0.0), 0.0, 1.0)).rgb;
    vec3 ghostC = texture2D(uTex, clamp(uv - vec2(0.032, 0.0), 0.0, 1.0)).rgb;
    vec3 image = source * 0.78 + ghostA * 0.13 + ghostB * 0.06 + ghostC * 0.03;

    image.r = mix(image.r, texture2D(uTex, clamp(uv + vec2(0.003, 0.0), 0.0, 1.0)).r, 0.5);
    image.b = mix(image.b, texture2D(uTex, clamp(uv - vec2(0.004, 0.0), 0.0, 1.0)).b, 0.5);

    float grain = hash21(gl_FragCoord.xy + frame * 23.0) - 0.5;
    float scan = sin(uv.y * uResolution.y * 3.14159265);
    image += grain * 0.025;
    image *= 0.95 + scan * 0.045;
    image = mix(vec3(dot(image, vec3(0.299, 0.587, 0.114))), image, 0.88);

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
