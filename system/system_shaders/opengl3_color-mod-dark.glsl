#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

void main(void) {
    vec4 ctx = texture2D(uTex, vUV);
    float adjusted_time = uTime * 0.09;
    float hue = mod((vUV.x + vUV.y) / sqrt(2.0) + adjusted_time, 1.0);
    vec3 hsvColor = vec3(hue, 1.0, 1.0);
    vec3 smoothColor = hsv2rgb(hsvColor);
    vec3 blendedColor = mix(ctx.rgb, smoothColor, 0.5);
    float modulation = (sin(uTime) + 1.0) / 2.0;

    vec3 darkColor = blendedColor * 0.5;
    vec3 brightColor = blendedColor * 1.5;

     vec3 finalColor = mix(darkColor, brightColor, modulation);

    gl_FragColor = vec4(finalColor, ctx.a);
}
