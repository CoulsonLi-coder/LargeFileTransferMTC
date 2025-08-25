#version 330 core
in vec2 TexCoord;

uniform sampler2D cameraTexture;

out vec4 FragColor;

// 纹理尺寸（需要从CPU传递）
uniform vec2 texSize;

void main()
{
    vec4 color = texture(cameraTexture, TexCoord);
    FragColor = color;
    // 简单的颜色反转效果，可替换为其他处理
    // FragColor = vec4(/*1.0 - */texture(cameraTexture, TexCoord).rgb, 1.0);

    // vec4 color = texture(cameraTexture, TexCoord);
    // // 基于 luminance 公式的精确灰度转换
    // float gray = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b;
    // FragColor = vec4(gray, gray, gray, color.a);

    // // 颜色反转：1.0减去每个颜色通道值
    // vec4 color = texture(cameraTexture, TexCoord);
    // FragColor = vec4(1.0 - color.rgb, color.a);

    // vec4 color = texture(cameraTexture, TexCoord);
    // float r = color.r;
    // float g = color.g;
    // float b = color.b;

    // // Sepia转换公式
    // float newR = min(0.393 * r + 0.769 * g + 0.189 * b, 1.0);
    // float newG = min(0.349 * r + 0.686 * g + 0.168 * b, 1.0);
    // float newB = min(0.272 * r + 0.534 * g + 0.131 * b, 1.0);

    // FragColor = vec4(newR, newG, newB, color.a);
}
