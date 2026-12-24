#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec4 xor_RGB(vec4 icolor, vec4 source) {
    ivec3 int_color;
    ivec4 isource = ivec4(source * 255);
    for (int i = 0; i < 3; ++i) {
        int_color[i] = int(255 * icolor[i]);
        int_color[i] = int_color[i] ^ isource[i];
        if (int_color[i] > 255)
            int_color[i] = int_color[i] % 255;
        icolor[i] = float(int_color[i]) / 255;
    }
    icolor.a = 1.0;
return icolor;
}

void main() {
    vec2 uv = vUV;
    float timeOffset = 0.05 * sin(uTime);
    vec3 redLayer = texture2D(uTex, uv + vec2(timeOffset, 0.0)).rgb;
    vec3 greenLayer = texture2D(uTex, uv).rgb;
    vec3 blueLayer = texture2D(uTex, uv - vec2(timeOffset, 0.0)).rgb;
    bool strobe = mod(floor(uTime * 2.0), 2.0) > 0.5;
    vec3 rgbStrobe = vec3(
        strobe ? redLayer.r : blueLayer.r,
        greenLayer.g,
        strobe ? blueLayer.b : redLayer.b
    );
    vec4 echoEffect = texture2D(uTex, uv + vec2(0.01 * sin(uTime), 0.01 * cos(uTime)));
    vec4 modified = mix(vec4(rgbStrobe, 1.0), echoEffect, 0.5);
    vec4 original = texture2D(uTex, uv);
    gl_FragColor = xor_RGB(original, modified);
}
