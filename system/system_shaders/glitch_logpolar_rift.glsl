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

vec2 wrapMirror(vec2 p) { return abs(fract(p) * 2.0 - 1.0); }

void main(void) {
    float t = uTime * 0.65;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.09;
    float r = length(p) + 1e-4;
    float a = atan(p.y, p.x);
    float fold = abs(fract((log(r) * 1.8 - t) / log(1.72)) - 0.5) * 2.0;
    a += sin(fold * 16.0 + t * 5.0) * 0.35;
    float rr = exp(fold * log(1.72));
    vec2 uv = wrapMirror(vec2(cos(a), sin(a)) * rr / vec2(aspect, 1.0) + 0.5);
    float glitch = step(0.86, sin(floor(vUV.y * 80.0) + t * 11.0) * 0.5 + 0.5);
    uv.x += glitch * sin(t + r * 30.0) * 0.09;
    uv += (mouseP - p) * 0.02 * (1.0 - smoothstep(0.0, 1.25, length(p - mouseP)));
    vec3 c = texture2D(uTex, uv).rgb;
    vec3 ring = 0.5 + 0.5 * cos(vec3(0.0, 2.2, 4.4) + fold * 8.0 + a * 2.0);
    gl_FragColor = vec4(mix(c, c * ring + ring * 0.2, 0.6), 1.0);
}
