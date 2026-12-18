/* Adapted for MasterX from MXVK shaders/C/codex_grad_fractal_solar_crown.glsl. */
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec4 iMouse;
uniform float uTime;
uniform vec2 uResolution;

mat2 rot(float a) {
    float s = sin(a), c = cos(a);
    return mat2(c, -s, s, c);
}

vec3 palette(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (vec3(0.05, 0.23, 0.48) + t));
}

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0) * 2.0;
    vec2 mouseUV = (iMouse.z > 0.0) ? (iMouse.xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.08;
    vec2 z = p;
    float glow = 0.0;
    for (int i = 0; i < 7; ++i) {
        z = abs(z) / max(dot(z, z), 0.22) - vec2(0.82, 0.48);
        z = rot(0.24 + 0.08 * sin(uTime + float(i))) * z;
        glow += exp(-8.0 * abs(length(z) - 0.62)) * 0.12;
    }
    float r = length(p);
    float corona = pow(max(0.0, 1.0 - r), 1.8) + glow;
    vec3 tex = texture2D(uTex, abs(fract(vUV + z * 0.018) * 2.0 - 1.0)).rgb;
    tex += vec3((mouseP - p) * 0.01 * smoothstep(1.35, 0.0, length(p - mouseP)), 0.0);
    vec3 grad = palette(glow + r * 0.35 - uTime * 0.08) * vec3(1.35, 0.9, 0.55);
    gl_FragColor= vec4(mix(tex, grad, 0.72) + grad * corona * 0.65, 1.0);
}
