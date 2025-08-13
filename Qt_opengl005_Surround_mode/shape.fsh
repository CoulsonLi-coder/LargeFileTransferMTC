#version 330 core
out vec4 FragColor;
in vec3 ourColor;
in vec2 myTexture;
// in vec2 textureEmoticon;
// uniform vec4 ourColor;
uniform sampler2D texture0;
uniform sampler2D texture1;
uniform sampler2D texture3;

void main()
{
    FragColor = texture(texture3, myTexture);
}
