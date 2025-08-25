#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;
out vec4 FragColor;

// 纹理尺寸（需要从CPU传递）
uniform vec2 texSize;

void main()
{
    vec2 texelSize = 1.0 / texSize;
    vec3 color = vec3(0.0);

    // 3x3 模糊核
    float kernel[9] = float[](
        1.0/16, 2.0/16, 1.0/16,
        2.0/16, 4.0/16, 2.0/16,
        1.0/16, 2.0/16, 1.0/16
    );

    int index = 0;
    for(int i = -1; i <= 1; i++)
    {
        for(int j = -1; j <= 1; j++)
        {
            color += texture(cameraTexture, TexCoord + vec2(j, i) * texelSize).rgb * kernel[index];
            index++;
        }
    }

    FragColor = vec4(color, 1.0);
}
