#version 330 core
in vec2 TexCoord;
uniform sampler2D cameraTexture;
out vec4 FragColor;

// 纹理采样器的尺寸
uniform vec2 texSize;

void main()
{
    // 计算像素步长
    vec2 texelSize = 1.0 / texSize;

    // 锐化卷积核
    float kernel[9] = float[](
        -1, -1, -1,
        -1,  9, -1,
        -1, -1, -1
    );

    // 采样周围像素并应用卷积
    vec3 color = vec3(0.0);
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
