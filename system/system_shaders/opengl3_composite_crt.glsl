#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float PI(){return 3.14159265358979323846;}

vec3 triadMask(vec2 uv){
    float px=floor(uv.x*uResolution.x);
    float m=mod(px,3.0);
    vec3 a=vec3(1.10,0.88,0.88);
    vec3 b=vec3(0.88,1.10,0.88);
    vec3 c=vec3(0.88,0.88,1.10);
    return mix(mix(c,b,step(1.0,m)),a,step(2.0,m));
}

float scanline(vec2 uv){
    float y=uv.y*uResolution.y;
    return 0.84+0.16*sin(PI()*y);
}

vec3 halation(vec2 uv){
    vec2 px=1.0/uResolution;
    vec3 s=vec3(0.0);
    s+=texture2D(uTex,uv+vec2( px.x, 0.0)).rgb*0.10;
    s+=texture2D(uTex,uv+vec2(-px.x, 0.0)).rgb*0.10;
    s+=texture2D(uTex,uv+vec2( 0.0, px.y)).rgb*0.10;
    s+=texture2D(uTex,uv+vec2( 0.0,-px.y)).rgb*0.10;
    s+=texture2D(uTex,uv+vec2( px.x, px.y)).rgb*0.06;
    s+=texture2D(uTex,uv+vec2(-px.x, px.y)).rgb*0.06;
    s+=texture2D(uTex,uv+vec2( px.x,-px.y)).rgb*0.06;
    s+=texture2D(uTex,uv+vec2(-px.x,-px.y)).rgb*0.06;
    return s;
}

void main(){
    vec2 uv=vUV;

    float jitter=(sin(uTime*120.0)+sin((uv.y+uTime*0.61)*87.0))*0.0005;
    uv.x+=jitter;

    vec2 center=vec2(0.5);
    vec2 dir=uv-center;
    float aberr=0.0016+0.0010*sin(uTime*0.8);
    float r=texture2D(uTex, uv+dir*aberr).r;
    float g=texture2D(uTex, uv).g;
    float b=texture2D(uTex, uv-dir*aberr).b;
    vec3 base=vec3(r,g,b);

    vec3 bloom=halation(uv)*0.35;
    vec3 linear=pow(base,vec3(2.2))+pow(bloom,vec3(2.2));

    float sl=scanline(uv);
    vec3 tri=triadMask(uv);
    float grille=0.94+0.06*sin(uv.x*uResolution.x*PI()*0.5);
    float flick=0.992+0.008*sin(uTime*360.0);

    vec3 shaped=linear*tri*sl*grille*flick;

    vec3 outc=pow(shaped,vec3(1.0/2.2));
    gl_FragColor=vec4(outc,1.0);
}
