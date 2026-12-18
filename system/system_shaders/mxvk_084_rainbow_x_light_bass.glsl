/* Adapted for MasterX from MXVK shaders/R/rainbow_x_light_bass.glsl. */
#ifdef GL_ES
precision mediump float;
#endif


varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float amp_peak;
uniform float amp_rms;
uniform float amp_smooth;
uniform float amp_low;
uniform float amp_mid;
uniform float amp_high;
uniform float iamp;

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    float aLow  = clamp(amp_low,  0.0, 1.0);
    float aMid  = clamp(amp_mid,  0.0, 1.0);
    float aHigh = clamp(amp_high, 0.0, 1.0);
    float aPk   = clamp(amp_peak, 0.0, 1.0);
    float aSmth = clamp(amp_smooth, 0.0, 1.0);

    vec2 centeredCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float angle = atan(centeredCoord.y, centeredCoord.x) + uTime;
    float radius = length(centeredCoord);

    float spiralFreq = 10.0 + aLow * 15.0;
    float spiralSpeed = mix(2.0, 5.0, aSmth);
    float spiral = sin(spiralFreq * angle - spiralSpeed * uTime) * exp(-3.0 * radius);

    float lightIntensity = 0.3 + aLow * 0.7;
    vec3 lightColor = vec3(0.1 + aLow * 0.4, 0.5 + aMid * 0.3, 0.8 + aHigh * 0.2);
    lightColor *= lightIntensity * (1.0 + spiral);
    lightColor = sin(lightColor * uTime);

    vec4 texColor = texture2D(uTex, vUV);

    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float t = mod(uTime, 15.0);
    float wave = sin(uv.x * (10.0 + aHigh * 8.0) + t * 2.0) * (0.1 + aPk * 0.15);
    float expand = 0.5 + 0.5 * sin(t * 2.0) + aLow * 0.3;
    vec2 spiral_uv = uv * expand + vec2(cos(t), sin(t)) * 0.2;
    float new_angle = atan(spiral_uv.y + wave, spiral_uv.x) + t * 2.0;
    vec3 rainbow_color = rainbow(new_angle / 6.28318 + aMid * 0.5);

    float blendAmt = 0.4 + aMid * 0.3;
    vec3 blended_color = mix(texColor.rgb * lightColor, rainbow_color, blendAmt);

    blended_color *= 1.0 + aPk * 0.6;

    gl_FragColor= vec4(sin(blended_color * t), texColor.a);
}
