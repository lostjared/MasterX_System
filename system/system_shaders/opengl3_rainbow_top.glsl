#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution; vec3 hsv2rgb(vec3 c) {
    c.x = fract(c.x);
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

void main() {
    vec2 uv = vUV;
    float timeScale = 0.2;
    float spatialScale = 3.0;
    float hue = (uv.x + uv.y) * spatialScale + uTime * timeScale;

    vec3 colorHue = hsv2rgb(vec3(hue, 1.0, 1.0));
    vec4 texColor = texture2D(uTex, uv);
    vec4 finalColor = vec4(texColor.rgb * colorHue, texColor.a);
    gl_FragColor = finalColor;
}
