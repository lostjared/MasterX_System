#version 450
layout(location = 0) in vec2 fragTexCoord;
layout(location = 2) in vec3 fragTint;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform sampler2D image;

void main() {
    float time = fragTint.x;
    float wave = sin(fragTexCoord.x * 10.0 + time * 5.0) + sin(fragTexCoord.y * 10.0 + time * 5.0);
    float fade = sin(clamp(time / 2.5, 0.0, 1.0) * 3.14159265);
    color = mix(texture(image, fragTexCoord), texture(image, fragTexCoord + vec2(wave * 0.03)), fade);
}
