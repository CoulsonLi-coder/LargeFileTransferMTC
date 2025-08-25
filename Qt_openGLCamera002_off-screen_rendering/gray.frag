#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;

out vec4 FragColor;

void main()
{
    vec4 color = texture(cameraTexture, TexCoord);
    float gray = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b;
    FragColor = vec4(gray, gray, gray, color.a);
}
