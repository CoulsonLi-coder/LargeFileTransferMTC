#version 330 core

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D cameraTexture;
uniform int filterType; // 0:原图, 1:灰度, 2:反色, 3:复古

void main()
{
    vec4 color = texture(cameraTexture, TexCoord);
    vec3 rgb = color.rgb;

    // 根据滤镜类型处理颜色
    if (filterType == 1) { // 灰度
        float gray = 0.299 * rgb.r + 0.587 * rgb.g + 0.114 * rgb.b;
        rgb = vec3(gray);
    }
    else if (filterType == 2) { // 反色
        rgb = 1.0 - rgb;
    }
    else if (filterType == 3) { // 复古
        float r = min(0.393 * rgb.r + 0.769 * rgb.g + 0.189 * rgb.b, 1.0);
        float g = min(0.349 * rgb.r + 0.686 * rgb.g + 0.168 * rgb.b, 1.0);
        float b = min(0.272 * rgb.r + 0.534 * rgb.g + 0.131 * rgb.b, 1.0);
        rgb = vec3(r, g, b);
    }

    FragColor = vec4(rgb, color.a);
}
