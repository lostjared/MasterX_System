/* Adapted for MasterX from MXVK shaders/C/codex_fractal_orchid.glsl. */
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec4 iMouse;
uniform float uTime;
uniform vec2 uResolution;

vec2 mirrorWrap(vec2 p) {
    return abs(fract(p) * 2.0 - 1.0);
}

mat2 rot(float a) {
    float s = sin(a), c = cos(a);
    return mat2(c, -s, s, c);
}

void main(void) {
    float t = uTime * 0.42;
    vec2 p = (vUV - 0.5) * 2.0;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    vec2 mouseUV = (iMouse.z > 0.0) ? (iMouse.xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= uResolution.x / max(uResolution.y, 1.0);
    p -= mouseP * 0.08;
    vec2 z = p;
    float trap = 10.0;
    for (int i = 0; i < 9; ++i) {
        z = abs(z) / max(dot(z, z), 0.18) - vec2(0.72 + 0.08 * sin(t), 0.48);
        z *= rot(0.35 + sin(t + float(i)) * 0.18);
        trap = min(trap, abs(z.x) + abs(z.y));
    }
    vec2 uv = mirrorWrap(vUV + z * 0.025);
    uv += (mouseP - p) * 0.02 * exp(-length(p - mouseP) * 2.5);
    vec3 src = texture2D(uTex, uv).rgb;
    float petals = exp(-trap * 3.2);
    vec3 orchid = 0.5 + 0.5 * cos(vec3(0.7, 2.0, 4.8) + petals * 5.0 + t * 2.0);
    vec3 c = mix(src * 0.65, src * orchid + orchid * 0.35, petals);
    gl_FragColor= vec4(c, 1.0);
}
