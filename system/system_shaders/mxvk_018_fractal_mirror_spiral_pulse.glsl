/* Adapted for MasterX from MXVK shaders/F/fractal_mirror_spiral_pulse.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
uniform float amp;
uniform float amp_low;
uniform float amp_mid;
uniform float amp_high;
uniform float amp_peak;
uniform float amp_smooth;
uniform float amp_rms;

const float PI = 3.1415926535897932384626433832795;

float pingPong(float x, float len) {
    float m = mod(x, len * 2.0);
    return m <= len ? m : len * 2.0 - m;
}

void main(void) {
    float aLow = clamp(amp_low, 0.0, 1.0);
    float aMid = clamp(amp_mid, 0.0, 1.0);
    float aHigh = clamp(amp_high, 0.0, 1.0);
    float aPk = clamp(amp_peak, 0.0, 1.0);
    float t = uTime;
    float aspect = uResolution.x / uResolution.y;
    vec2 ar = vec2(aspect, 1.0);
    vec2 ctr = vec2(0.5);

    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    vec2 p = (uv - ctr) * ar;
    float rD = length(p) + 1e-6;
    float ang = atan(p.y, p.x);

    float spiralAmt = 0.6 + 1.0 * aPk;
    ang += spiralAmt * sin(rD * 8.0 + t * 1.2);
    float pulse = 1.0 + 0.3 * aLow * sin(t * 4.0);
    rD *= pulse;

    float base_ = 1.8 + 0.2 * pingPong(t * 0.2, 5.0);
    float period = log(base_) * pingPong(t * PI, 5.0);
    float k = fract((log(rD) - t * 0.5) / max(period, 0.01));
    float rw = exp(k * max(period, 0.01));
    vec2 pwrap = vec2(cos(ang), sin(ang)) * rw;
    vec2 logUV = fract(pwrap / ar + ctr);
    logUV = 1.0 - abs(1.0 - 2.0 * logUV);

    vec4 tex = texture2D(uTex, logUV);
    float vign = 1.0 - smoothstep(0.6, 1.2, length((vUV - ctr) * ar));
    tex.rgb *= 0.85 + 0.3 * vign;
    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.0 + aLow * 0.3, 1.0, 1.0 + aHigh * 0.25), aPk);
    gl_FragColor= tex;
}
