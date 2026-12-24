#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float h1(float n){return fract(sin(n)*43758.5453123);}
vec2 h2(float n){return fract(sin(vec2(n,n+1.0))*vec2(43758.5453,22578.1459));}

void main(void){
    float rate = 0.4;
    float t = uTime*rate;
    float t0 = floor(t);
    float a = fract(t);
    float s = a*a*(3.0-2.0*a);

    vec2 p0 = 0.2 + h2(t0)*0.6;
    vec2 p1 = 0.2 + h2(t0+1.0)*0.6;
    vec2 center = mix(p0,p1,s);

    float r0 = 0.35 + 0.1*h1(t0*1.7);
    float r1 = 0.35 + 0.1*h1((t0+1.0)*1.7);
    float radius = mix(r0,r1,s);

    vec2 uv = vUV;
    vec2 d = uv - center;
    float len = length(d)/radius;

    float wob = 0.12 + 0.06*h1(t0*2.3);
    vec2 distort = d * (1.0 + wob * sin(uTime*1.6 + len*22.0));
    vec2 coord = clamp(center + sin(distort * uTime), 0.001, 0.999);

    vec4 texColor = texture2D(uTex, coord);
    float bubble = smoothstep(0.8, 1.0, 1.0 - len);
    gl_FragColor = mix(texColor, vec4(1.0), bubble);
}
