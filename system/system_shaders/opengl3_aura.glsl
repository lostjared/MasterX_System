#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
const float PI = 3.1415926535897932384626433832795;

float pingPong(float x, float length){
    float m = mod(x, length*2.0);
    return m <= length ? m : length*2.0 - m;
}

vec3 hsv2rgb(vec3 c){
    vec4 K=vec4(1.0,2.0/3.0,1.0/3.0,3.0);
    vec3 p=abs(fract(c.xxx+K.xyz)*6.0-K.www);
    return c.z*mix(K.xxx,clamp(p-K.xxx,0.0,1.0),c.y);
}

void main(void){
    vec2 uv = vUV * 2.0 - 1.0;
    uv.x *= uResolution.x / uResolution.y;
    float radius = mix(0.8, 1.2, 0.5 + 0.5 * sin(uTime * 1.3));
    radius *= 2;
    float r = length(uv);
    float glow = 1.0 - smoothstep(radius - 0.25, radius, r) * pingPong(uTime, 5.0);
    float ang = atan(uv.y, uv.x);
    vec3 grad = hsv2rgb(vec3(fract(ang / (2.0 * PI) + uTime * 0.05), 0.8, 1.0));
    vec4 base = texture2D(uTex, vUV);
    vec3 aura = grad * glow * (0.8 + 0.2 * sin(uTime * 2.0));
    gl_FragColor = vec4(base.rgb + aura * (1.0 - base.rgb), base.a);
}
