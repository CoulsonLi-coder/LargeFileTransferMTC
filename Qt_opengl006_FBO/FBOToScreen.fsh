#version 330 core
in vec2 texCoord;               // 从顶点着色器接收的纹理坐标
out vec4 outColor;              // 输出到屏幕的颜色

uniform sampler2D screenTexture; // FBO 颜色纹理采样器
uniform bool useGrayscale;       // 灰度效果开关

void main() {
    // 从 FBO 纹理中采样颜色
    vec3 color = texture(screenTexture, texCoord).rgb;

    if (useGrayscale) {
        // 灰度转换公式（ luminance = 0.299*R + 0.587*G + 0.114*B ）
        float gray = dot(color, vec3(0.299, 0.587, 0.114));
        outColor = vec4(gray, gray, gray, 1.0); // 输出灰度
    } else {
        outColor = vec4(color, 1.0); // 输出原始颜色
    }
}
