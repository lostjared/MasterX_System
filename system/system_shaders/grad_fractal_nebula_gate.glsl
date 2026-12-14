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

vec3 palette(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (vec3(0.62, 0.34, 0.08) + t));
}

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.09;
    float r = length(p) + 0.0001;
    float a = atan(p.y, p.x);
    vec2 dir = vec2(cos(a), sin(a));
    float fold = fract((log(r) * 1.7 - uTime * 0.45) / log(1.68));
    a += sin(fold * 14.0 + uTime * 1.7) * 0.42;
    vec2 q = dir * exp(fold * log(1.68));
    for (int i = 0; i < 4; ++i) {
        q = abs(q * 1.45) - vec2(0.55, 0.38);
    }
    vec2 uv = abs(fract(q / vec2(aspect, 1.0) + 0.5) * 2.0 - 1.0);
    uv += (mouseP - p) * 0.03 * (1.0 - smoothstep(0.0, 1.35, length(p - mouseP)));
    vec3 tex = texture2D(uTex, uv).rgb;
    float gate = pow(abs(sin(fold * 18.0 + uTime * 2.0)), 7.0);
    vec3 grad = palette(fold + dot(dir, vec2(0.11, 0.07)) + length(q) * 0.1);
    gl_FragColor = vec4(mix(tex * 0.55, grad, 0.78) + grad * gate * 0.7, 1.0);
}
