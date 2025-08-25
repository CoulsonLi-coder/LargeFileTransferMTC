#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;

out vec4 FragColor;

void main()
{
    FragColor = texture(cameraTexture, TexCoord);
}
