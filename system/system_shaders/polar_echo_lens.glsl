#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec2 mirrorWrap(vec2 p) {
    return abs(fract(p) * 2.0 - 1.0);
}

void main(void) {
    float t = uTime * 0.45;
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= uResolution.x / max(uResolution.y, 1.0);
    p -= mouseP * 0.08;
    float r = length(p);
    float a = atan(p.y, p.x);
    float lens = 1.0 / max(0.18, r + 0.08 * sin(a * 5.0 + t));
    vec2 q = vec2(a / 6.283185 + 0.5 + t * 0.05, fract(lens * 0.23 - t * 0.08));
    vec3 acc = vec3(0.0);
    acc += texture2D(uTex, mirrorWrap(q)).rgb * 0.50;
    acc += texture2D(uTex, mirrorWrap(q + vec2(0.033, 0.061))).rgb * 0.25;
    acc += texture2D(uTex, mirrorWrap(q - vec2(0.071, 0.027))).rgb * 0.25;
    acc += texture2D(uTex, mirrorWrap(q + (mouseP - p) * 0.04)).rgb * (1.0 - smoothstep(0.0, 1.25, length(p - mouseP))) * 0.18;
    float rings = smoothstep(0.96, 1.0, sin(lens * 10.0 + t * 4.0) * 0.5 + 0.5);
    vec3 tint = 0.55 + 0.45 * cos(vec3(0.4, 2.5, 4.6) + a * 2.0 - t);
    gl_FragColor = vec4(acc * (0.82 + rings * 0.55) + tint * rings * 0.25, 1.0);
}
