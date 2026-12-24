#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;

void main(void){
    vec2 normCoord = gl_FragCoord.xy / uResolution.xy;
    float aspect = uResolution.x / uResolution.y;

    vec2 p = normCoord - 0.5;
    p.x *= aspect;

    float eps = 1e-6;
    float r = length(p) + eps;
    float theta = atan(p.y, p.x);

    float base = 1.7;
    float period = log(base);
    float t = uTime * 0.5;

    float k = fract((log(r) - t) / period);
    float rw = exp(k * period);

    float twistAmount = 15.0;
    theta += (1.0 - clamp(rw, 0.0, 1.0)) * twistAmount * sin(uTime) + t * 1.5707963;

    vec2 q = vec2(cos(theta), sin(theta)) * rw;
    q.x /= aspect;

    vec2 uv = fract(q + 0.5);
    gl_FragColor = texture2D(uTex, uv);
}
