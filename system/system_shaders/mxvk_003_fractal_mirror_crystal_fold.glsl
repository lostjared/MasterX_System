/* Adapted for MasterX from MXVK shaders/F/fractal_mirror_crystal_fold.glsl. */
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

const float TAU = 6.28318530718;

vec2 rotateUV(vec2 uv, float angle, vec2 c, float aspect) {
    float s = sin(angle), cc = cos(angle);
    vec2 p = uv - c;
    p.x *= aspect;
    p = mat2(cc, -s, s, cc) * p;
    p.x /= aspect;
    return p + c;
}

vec2 diamondFold(vec2 uv, vec2 c, float aspect) {
    vec2 p = (uv - c) * vec2(aspect, 1.0);
    p = abs(p);
    if (p.y > p.x) p = p.yx;
    p.x /= aspect;
    return p + c;
}

vec2 reflectUV(vec2 uv, float segments, vec2 c, float aspect) {
    vec2 p = uv - c;
    p.x *= aspect;
    float ang = atan(p.y, p.x);
    float rad = length(p);
    float step_ = TAU / segments;
    ang = mod(ang, step_);
    ang = abs(ang - step_ * 0.5);
    vec2 r = vec2(cos(ang), sin(ang)) * rad;
    r.x /= aspect;
    return r + c;
}

void main(void) {
    float aLow = clamp(amp_low, 0.0, 1.0);
    float aMid = clamp(amp_mid, 0.0, 1.0);
    float aHigh = clamp(amp_high, 0.0, 1.0);
    float aPk = clamp(amp_peak, 0.0, 1.0);
    float t = uTime;
    float aspect = uResolution.x / uResolution.y;
    vec2 ctr = vec2(0.5);

    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);

    float seg = 6.0 + 2.0 * aMid;
    uv = reflectUV(uv, seg, ctr, aspect);
    uv = diamondFold(uv, ctr, aspect);

    for (int i = 0; i < 5; i++) {
        float fi = float(i);
        float facetAngle = fi * 0.618 + t * 0.1 + aLow * 0.3;
        uv = abs((uv - ctr) * (1.3 + 0.1 * sin(t * 0.4 + fi))) + ctr;
        uv = rotateUV(uv, facetAngle, ctr, aspect);
    }
    uv = 1.0 - abs(1.0 - 2.0 * fract(uv));

    vec4 tex = texture2D(uTex, uv);

    float sparkle = sin(length(vUV - 0.5) * 50.0 + t * 8.0) * 0.5 + 0.5;
    sparkle = pow(sparkle, 8.0) * aHigh * 0.3;
    tex.rgb += sparkle;

    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.0 + aLow * 0.3, 1.0, 1.0 + aHigh * 0.25), aPk);
    gl_FragColor= vec4(clamp(tex.rgb, 0.0, 1.0), 1.0);
}
