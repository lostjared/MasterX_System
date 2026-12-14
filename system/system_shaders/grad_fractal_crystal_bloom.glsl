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
    return 0.5 + 0.5 * cos(6.28318 * (vec3(0.78, 0.95, 0.18) + t));
}

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.08;
    float a = atan(p.y, p.x);
    float r = length(p);
    float seg = 10.0;
    a = abs(mod(a + uTime * 0.18, 6.28318 / seg) - 3.14159 / seg);
    vec2 z = vec2(cos(a), sin(a)) * r * 2.2;
    float shard = 0.0;
    for (int i = 0; i < 5; ++i) {
        z = abs(z * 1.32) - vec2(0.46, 0.31);
        shard += (1.0 - smoothstep(0.0, 0.035, abs(z.x + z.y)));
    }
    z += (mouseP - p) * 0.03 * (1.0 - smoothstep(0.0, 1.35, length(p - mouseP)));
    vec2 uv = abs(fract(vUV + z * 0.045) * 2.0 - 1.0);
    vec3 tex = texture2D(uTex, uv).rgb;
    vec3 grad = palette(r * 0.8 + shard * 0.14 - uTime * 0.06);
    gl_FragColor = vec4(mix(tex, grad, 0.66) + grad * shard * 0.22, 1.0);
}
