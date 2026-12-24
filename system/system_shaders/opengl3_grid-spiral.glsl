#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec4 base = texture2D(uTex, vUV);
    float sparkle = abs(sin(uTime * 10.0 + vUV.x * 100.0) * cos(uTime * 15.0 + vUV.y * 100.0));
    vec3 magicalColor = vec3(sin(uTime * 2.0) * 0.5 + 0.5, cos(uTime * 3.0) * 0.5 + 0.5, sin(uTime * 4.0) * 0.5 + 0.5);
    vec3 glow = magicalColor * sparkle;

    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float r = length(p);
    float ang = atan(p.y, p.x) + uTime * 0.5 + r * 8.0;
    vec2 s = vec2(cos(ang), sin(ang)) * r;
    s.x /= (uResolution.x / uResolution.y);
    s += 0.5;

    float N = 18.0;
    vec2 q = s * N;
    vec2 g = abs(fract(q) - 0.5);
    vec2 w = fwidth(q);
    float lx = 1.0 - smoothstep(0.0, w.x * 1.5, g.x);
    float ly = 1.0 - smoothstep(0.0, w.y * 1.5, g.y);
    float grid = max(lx, ly);

    vec3 spiralColor = 0.5 + 0.5 * cos(vec3(0.0, 2.0, 4.0) + ang * 4.0 + uTime * 2.0);
    vec3 gridRGB = spiralColor * grid * 0.65;

    vec3 rgb = clamp(base.rgb + glow + gridRGB, 0.0, 1.0);
    gl_FragColor = vec4(rgb, base.a);
}
