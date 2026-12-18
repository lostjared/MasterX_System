/* Adapted for MasterX from MXVK shaders/F/fractal_mirror_helix_mirror.glsl. */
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

void main(void) {
    float aLow = clamp(amp_low, 0.0, 1.0);
    float aMid = clamp(amp_mid, 0.0, 1.0);
    float aHigh = clamp(amp_high, 0.0, 1.0);
    float aPk = clamp(amp_peak, 0.0, 1.0);
    float t = uTime;
    float aspect = uResolution.x / uResolution.y;
    vec2 ctr = vec2(0.5);

    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    vec2 p = (uv - ctr) * vec2(aspect, 1.0);
    float rD = length(p);
    float ang = atan(p.y, p.x);

    float helixTwist = 3.0 + 2.0 * aMid;
    float helixPhase = t * 1.5 * (1.0 + aLow * 0.5);
    ang += rD * helixTwist + helixPhase;

    float seg = 6.0;
    float step_ = 2.0 * PI / seg;
    ang = mod(ang, step_);
    ang = abs(ang - step_ * 0.5);

    vec2 helixUV = vec2(cos(ang), sin(ang)) * rD;
    helixUV.x /= aspect;
    helixUV += ctr;
    helixUV = 1.0 - abs(1.0 - 2.0 * fract(helixUV));

    vec4 tex = texture2D(uTex, helixUV);
    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.0 + aLow * 0.3, 1.0, 1.0 + aHigh * 0.25), aPk);
    gl_FragColor= tex;
}
