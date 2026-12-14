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
    return 0.5 + 0.5 * cos(6.28318 * (vec3(0.48, 0.66, 0.9) + t));
}

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0) * 2.0;
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.08;
    vec2 z = p;
    float foam = 0.0;
    for (int i = 0; i < 6; ++i) {
        z = abs(z) / max(dot(z, z), 0.16) - vec2(0.58 + 0.05 * sin(uTime), 0.7);
        z += 0.035 * sin(z.yx * 6.0 + uTime + float(i));
        foam += exp(-12.0 * abs(length(z) - 0.72)) * 0.12;
    }
    vec2 uv = abs(fract(vUV + z * 0.015 + vec2(sin(z.y * 5.0) * 0.02, 0.0)) * 2.0 - 1.0);
    uv += (mouseP - p) * 0.02 * (1.0 - smoothstep(0.0, 1.35, length(p - mouseP)));
    vec3 tex = texture2D(uTex, uv).rgb;
    vec3 grad = palette(foam + length(p) * 0.25 + uTime * 0.035) * vec3(0.45, 1.1, 1.45);
    gl_FragColor = vec4(mix(tex * 0.5, grad, 0.76) + grad * foam * 0.6, 1.0);
}
