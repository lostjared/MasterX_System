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

vec3 hue2rgb(float h) {
    h = mod(h, 1.0);
    float r = abs(h * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(h * 6.0 - 2.0);
    float b = 2.0 - abs(h * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

vec4 enhancedBlur(sampler2D image, vec2 uv, vec2 resolution) {
    vec2 texelSize = 1.0 / resolution;
    vec4 result = vec4(0.0);
    float totalWeight = 0.0;

    int radius = 5;
    for (int x = -radius; x <= radius; ++x) {
        for (int y = -radius; y <= radius; ++y) {
            float distance = length(vec2(x, y));
            float sigma = float(radius) / 2.0;
            float weight = exp(-distance * distance / (2.0 * sigma * sigma));
            vec2 offset = vec2(float(x), float(y)) * texelSize;
            result += texture2D(image, uv + offset) * weight;
            totalWeight += weight;
        }
    }
    return result / totalWeight;
}

vec4 xor_RGB(vec4 icolor, vec4 source) {
    ivec3 int_color = ivec3(icolor.rgb * 255.0);
    ivec3 isource = ivec3(source.rgb * 255.0);
    for(int i = 0; i < 3; ++i) {
        int_color[i] = int_color[i] ^ isource[i];
        int_color[i] = int_color[i] % 256;
        icolor[i] = float(int_color[i]) / 255.0;
    }
    icolor.a = 1.0;
return icolor;
}

void main(void) {
    vec2 uv = vUV;
    uv.x += sin(uv.y * 20.0 + uTime * 2.0) * 0.005;
    uv.y += cos(uv.x * 20.0 + uTime * 2.0) * 0.005;
    vec4 tcolor = enhancedBlur(uTex, uv, uResolution);
    vec4 modulatedColor = vec4(tcolor.rgb * uTime, tcolor.a);
    gl_FragColor = xor_RGB(tcolor, modulatedColor);
    gl_FragColor.rgb = pow(gl_FragColor.rgb, vec3(1.2));
}
