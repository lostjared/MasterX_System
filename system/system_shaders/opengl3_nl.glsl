#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;
uniform sampler2D uTex;


float rand(vec2 co){
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec4 xor_RGB(vec4 icolor, ivec4 isource) {
    ivec3 int_color;
    for(int i = 0; i < 3; ++i) {
        int_color[i] = int(255 * icolor[i]);
        int_color[i] = int_color[i]^isource[i];
        if(int_color[i] > 255)
            int_color[i] = int_color[i]%255;
        icolor[i] = float(int_color[i])/255;
    }
    icolor.a = 1.0;
return icolor;
}

vec3 smoothBaseColor(float t) {
    vec3 colors[3] = vec3[](vec3(0.1, 0.1, 0.2), vec3(0.05, 0.05, 0.15), vec3(0.15, 0.15, 0.25));
    float index = fract(t * 0.1);
    float transition = sin(index * 3.14159265 * 2.0) * 0.5 + 0.5;
    int i = int(fract(t * 0.05) * 3.0);
    int next = (i + 1) % 3;
    return mix(colors[i], colors[next], transition);
}

void main(void) {
    float aspectRatio = uResolution.x / uResolution.y;
    vec2 adjustedTC = vUV;
    adjustedTC.y /= aspectRatio;
    vec2 center = vec2(0.5, 0.5);
    vec2 toCenter = adjustedTC - center;
    float dist = length(toCenter) * aspectRatio;
    vec3 baseColor = smoothBaseColor(uTime);
    float wave1 = sin(vUV.x * 3.0 + uTime * 1.5) * 0.5 + 0.5;
    float wave2 = sin(vUV.y * 2.0 + uTime * 2.0 + cos(vUV.x * 5.0)) * 0.5 + 0.5;
    float auroraFactor = wave1 * wave2;
    vec3 auroraColor = mix(vec3(0.0, 1.0, 0.0), vec3(0.0, 0.5, 1.0), wave2);
    vec3 finalColor = mix(baseColor, auroraColor, auroraFactor * 0.6);
    vec4 ocolor = texture2D(uTex, vUV);
    gl_FragColor = vec4(finalColor, 1.0);
    gl_FragColor *= uTime;
    gl_FragColor = mix(gl_FragColor, texture2D(uTex, vUV), 0.5);
    gl_FragColor = xor_RGB(gl_FragColor, ivec4(ocolor * 255));
}
