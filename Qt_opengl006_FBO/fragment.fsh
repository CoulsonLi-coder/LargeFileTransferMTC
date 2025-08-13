#version 330 core
in vec3 fragColor;  // 从顶点着色器接收的颜色
out vec4 outColor;  // 输出到帧缓冲的颜色

void main() {
    outColor = vec4(fragColor, 1.0);  // 输出颜色（带 alpha 通道）
}
