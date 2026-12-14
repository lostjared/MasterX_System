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

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 wrapMirror(vec2 p) { return abs(fract(p) * 2.0 - 1.0); }

void main(void) {
    float t = uTime;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = vUV - 0.5;
    p.x *= aspect;
    vec2 mouseUV = vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.10;
    vec2 z = p;
    float trap = 1.0;
    for (int i = 0; i < 5; ++i) {
        z = abs(z) / max(dot(z, z), 0.18) - vec2(0.78, 0.52 + 0.07 * sin(t));
        trap = min(trap, length(fract(z * 2.0) - 0.5));
    }
    float row = floor(vUV.y * 72.0);
    float tear = (hash(vec2(row, floor(t * 8.0))) - 0.5) * (1.0 - smoothstep(0.02, 0.28, trap));
    tear += (1.0 - smoothstep(0.0, 1.15, length(p - mouseP))) * 0.25;
    vec2 uv = wrapMirror(vUV + z * 0.018 + vec2(tear * 0.18, 0.0));
    vec2 off = normalize(z + 1e-5) * (0.006 + 0.04 * (1.0 - smoothstep(0.0, 0.16, trap)));
    vec3 c;
    c.r = texture2D(uTex, wrapMirror(uv + off)).r;
    c.g = texture2D(uTex, uv).g;
    c.b = texture2D(uTex, wrapMirror(uv - off)).b;
    vec3 neon = 0.5 + 0.5 * cos(vec3(0.0, 2.1, 4.2) + trap * 18.0 - t * 3.0);
    gl_FragColor = vec4(mix(c, c * neon + neon * 0.18, 0.55), 1.0);
}
