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

float hash(vec2 p) { return fract(sin(dot(p, vec2(89.4, 23.7))) * 43758.5453); }
vec2 wrapMirror(vec2 p) { return abs(fract(p) * 2.0 - 1.0); }

void main(void) {
    float t = uTime;
    vec2 p = vUV - 0.5;
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= uResolution.x / max(uResolution.y, 1.0);
    p -= mouseP * 0.08;
    vec2 q = p;
    float mask = 0.0;
    for (int i = 0; i < 6; ++i) {
        q = abs(q * (1.38 + 0.08 * sin(t + float(i)))) - 0.33;
        mask += step(0.47, fract((q.x + q.y) * 12.0 + float(i) + t));
    }
    float bands = floor(vUV.y * 64.0);
    float jump = (hash(vec2(bands, floor(t * 12.0))) - 0.5) * step(3.0, mask);
    vec2 uv = wrapMirror(vUV + q * 0.05 + vec2(jump * 0.16, 0.0));
    uv += (mouseP - p) * 0.02 * (1.0 - smoothstep(0.0, 1.25, length(p - mouseP)));
    vec3 a = texture2D(uTex, uv).rgb;
    vec3 b = texture2D(uTex, wrapMirror(uv.yx + 0.17 * sin(t))).bgr;
    vec3 xorish = abs(a - b);
    vec3 acid = 0.5 + 0.5 * cos(vec3(0.0, 2.4, 4.8) + mask + t * 3.0);
    gl_FragColor = vec4(mix(a, xorish * acid + acid * 0.18, 0.68), 1.0);
}
