#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;

out vec4 FragColor;

void main()
{
    vec4 color = texture(cameraTexture, TexCoord);
    float r = color.r;
    float g = color.g;
    float b = color.b;

    // Sepia转换公式
    float newR = min(0.393 * r + 0.769 * g + 0.189 * b, 1.0);
    float newG = min(0.349 * r + 0.686 * g + 0.168 * b, 1.0);
    float newB = min(0.272 * r + 0.534 * g + 0.131 * b, 1.0);

    FragColor = vec4(newR, newG, newB, color.a);
}
