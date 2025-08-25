#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;
out vec4 FragColor;

void main()
{
    vec4 color = texture(cameraTexture, TexCoord);
    // 颜色反转：1.0减去每个颜色通道值
    FragColor = vec4(1.0 - color.rgb, color.a);
}
