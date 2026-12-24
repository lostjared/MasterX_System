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

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0/3.0, 1.0/3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

void main(void) {
    vec2 uv = vUV * uResolution.xy / uResolution.y;
    float pattern = sin(uv.x * 10.0) * cos(uv.y * 10.0);

    pattern = (pattern + 1.0) * 0.5;

    float reveal = 1.0;

    float cracks = step(pattern, reveal);

    float hue = pattern * 6.0;
    
    

    vec3 colorRGB = hsv2rgb(vec3(sin(hue * uTime), 1.0, 1.0));

    float time_t = pingPong(uTime, 8.0) + 2.0;
    gl_FragColor = vec4(colorRGB * cracks * time_t, 1.0);
    gl_FragColor = mix(sin(gl_FragColor * time_t),gl_FragColor + tan(texture2D(uTex,vUV) * time_t), 0.5);
    gl_FragColor.a = 1.0;
}
