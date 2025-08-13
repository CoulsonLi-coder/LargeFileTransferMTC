#version 330 core
layout (location = 0) in vec3 aPos;    // 位置属性（layout 0 对应顶点数据）
layout (location = 1) in vec3 aColor;  // 颜色属性（layout 1 对应顶点数据）

out vec3 fragColor;  // 传递给片段着色器的颜色

void main() {
    gl_Position = vec4(aPos, 1.0);  // 设置顶点最终位置
    fragColor = aColor;             // 将颜色传递给片段着色器
}
