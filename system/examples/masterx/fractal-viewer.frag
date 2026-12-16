#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying mediump vec2 vUV;
#else
varying vec2 vUV;
#endif

uniform vec2 uResolution;
uniform vec2 uCenter;
uniform float uZoom;
uniform float uIterations;
uniform float uPalette;

void main() {
    float aspect = uResolution.x / uResolution.y;
    float span = min(3.0, 3.6 / aspect) * exp2(-uZoom);
    vec2 c = uCenter + (vUV - 0.5) * vec2(aspect, -1.0) * span;
    vec3 interior = vec3(0.015, 0.024, 0.047);

    // The main cardioid and the period-two bulb never escape.
    float x = c.x - 0.25;
    float q = x * x + c.y * c.y;
    vec2 bulb = c + vec2(1.0, 0.0);
    if (q * (q + x) <= 0.25 * c.y * c.y || dot(bulb, bulb) <= 0.0625) {
        gl_FragColor = vec4(interior, 1.0);
        return;
    }

    vec2 z = vec2(0.0);
    for (int i = 0; i < 256; ++i) {
        if (float(i) >= uIterations)
            break;
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        float radiusSquared = dot(z, z);
        if (radiusSquared > 16.0) {
            float escape = max(0.0, float(i) + 2.0 - log2(0.5 * log2(radiusSquared)));
            float phase = 0.18 * log2(1.0 + escape) + uPalette;
            vec3 color = 0.53 + 0.43 * cos(6.2831853 * (phase + vec3(0.12, 0.36, 0.64)));
            float glow = 0.18 + 0.82 * smoothstep(1.0, 12.0, escape);
            gl_FragColor = vec4(mix(interior, color, glow), 1.0);
            return;
        }
    }
    gl_FragColor = vec4(interior, 1.0);
}
