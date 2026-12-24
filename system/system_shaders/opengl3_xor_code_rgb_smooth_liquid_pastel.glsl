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

vec3 pastel(float t) {
    vec3 vivid = 0.5 + 0.5 * cos(6.2831853 * (t + vec3(0.00, 0.32, 0.66)));
    return mix(vivid, vec3(1.0), 0.34);
}

vec3 bilateral9(vec2 uv) {
    vec2 px = 1.6 / max(uResolution, vec2(1.0));
    vec3 center = texture2D(uTex, uv).rgb;
    vec3 sum = center * 2.5;
    float total = 2.5;
    for (int i = 0; i < 8; ++i) {
        float angle = float(i) * 0.78539816339;
        vec2 offset = vec2(cos(angle), sin(angle)) * px;
        vec3 sampleColor = texture2D(uTex, uv + offset).rgb;
        float weight = exp(-dot(sampleColor - center, sampleColor - center) * 10.0);
        sum += sampleColor * weight;
        total += weight;
    }
    return sum / total;
}

void main(void) {
    vec2 p = vUV - 0.5;
    float flowA = sin(p.y * 9.0 + uTime * 0.65 + sin(p.x * 5.0) * 2.0);
    float flowB = cos(p.x * 8.0 - uTime * 0.52 + sin(p.y * 6.0) * 2.0);
    vec2 flow = vec2(flowA, flowB) * 0.009;

    vec3 base = bilateral9(vUV + flow);
    vec3 echo = bilateral9(vUV - flow).gbr;
    float luminance = dot(base, vec3(0.299, 0.587, 0.114));
    vec3 bits = xorColor(base, echo * (1.35 + luminance * 0.6));
    vec3 tint = pastel(luminance * 0.55 + (flowA + flowB) * 0.08 + uTime * 0.018);

    vec3 result = mix(base, bits, 0.26);
    result = mix(result, result * tint, 0.34);
    result = mix(result, tint, 0.12);
    result = smoothstep(vec3(-0.05), vec3(1.05), result);
    gl_FragColor = vec4(clamp(result, 0.0, 1.0), texture2D(uTex, vUV).a);
}
