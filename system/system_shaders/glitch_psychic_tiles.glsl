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

float hash(vec2 p) { return fract(sin(dot(p, vec2(113.1, 271.9))) * 43758.5453); }
vec2 wrapMirror(vec2 p) { return abs(fract(p) * 2.0 - 1.0); }

void main(void) {
    float t = uTime;
    vec2 grid = vec2(14.0, 10.0);
    vec2 cell = floor(vUV * grid);
    vec2 f = fract(vUV * grid) - 0.5;
    vec2 mouseUV = vec2(0.5);
    vec2 mouseCell = floor(mouseUV * grid);
    float mousePull = (1.0 - smoothstep(0.0, 3.5, distance(cell, mouseCell)));
    float h = hash(cell + floor(t * 3.0));
    vec2 q = f;
    for (int i = 0; i < 4; ++i) {
        q = abs(q * (1.55 + 0.1 * h)) - 0.42;
        q = mat2(0.71, -0.71, 0.71, 0.71) * q;
    }
    q += (mouseUV - (cell + 0.5) / grid) * mousePull * 0.45;
    vec2 uv = (cell + 0.5 + q + vec2((h - 0.5) * 0.35, 0.0)) / grid;
    uv += vec2(sin(cell.y + t * 4.0), cos(cell.x - t * 3.0)) * 0.01;
    vec3 c = texture2D(uTex, wrapMirror(uv)).rgb;
    float edge = (1.0 - smoothstep(0.38, 0.48, max(abs(f.x), abs(f.y))));
    vec3 aura = 0.5 + 0.5 * cos(vec3(0.1, 2.4, 4.8) + h * 8.0 + length(q) * 12.0);
    gl_FragColor = vec4(mix(aura * 0.15, c * aura + aura * 0.25, edge), 1.0);
}
