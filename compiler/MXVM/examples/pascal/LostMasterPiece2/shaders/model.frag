#version 450
layout(location=0) in vec2 tc;
layout(location=1) in vec3 surface;
layout(location=2) in vec3 world;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D blockImage;
void main() {
    vec3 normal = normalize(surface);
    vec3 light = normalize(vec3(0,3,2) - world);
    float diffuse = max(dot(normal, light), 0.0);
    vec3 eye = normalize(vec3(0,0,10) - world);
    float specular = pow(max(dot(eye, reflect(-light, normal)), 0.0), 32.0);
    color = vec4(texture(blockImage, tc).rgb * (0.42 + 0.85 * diffuse) + 0.28 * specular, 1.0);
}
