#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

uvec3 bytes(vec3 c) {
    return uvec3(clamp(floor(c * 255.0 + 0.5), 0.0, 255.0));
}

vec3 xorColor(vec3 a, vec3 b) {
    return vec3((bytes(a) ^ bytes(b)) & uvec3(255u)) / 255.0;
}

vec3 spectrum(float t) {
    return 0.55 + 0.45 * cos(6.2831853 * (t + vec3(0.0, 0.27, 0.63)));
}

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    float warp = sin(p.y * 18.0 + uTime * 2.0) * 0.035;
    float weft = cos(p.x * 21.0 - uTime * 1.6) * 0.035;
    vec2 uvA = vUV + vec2(warp, weft);
    vec2 uvB = vUV + vec2(weft, -warp);

    vec3 a = texture2D(uTex, uvA).rgb;
    vec3 b = texture2D(uTex, uvB).gbr;
    float overUnder = step(0.0, sin(p.x * 28.0) * sin(p.y * 28.0));
    vec3 woven = xorColor(a, b * (1.2 + overUnder * 1.3));

    float thread = pow(abs(sin(p.x * 28.0 + p.y * 28.0 - uTime * 3.0)), 10.0);
    vec3 tintA = spectrum(p.x * 0.3 + uTime * 0.03);
    vec3 tintB = spectrum(p.y * 0.3 - uTime * 0.025 + 0.4);
    vec3 tint = mix(tintA, tintB, overUnder);
    vec3 result = mix(mix(a, woven, 0.55), woven * tint * 1.3, 0.38);
    result += tint * thread * 0.38;
    gl_FragColor = vec4(clamp(result, 0.0, 1.0), texture2D(uTex, vUV).a);
}
