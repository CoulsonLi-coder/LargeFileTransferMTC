#version 330 core
layout (location = 0) in vec3 aPos;      // 位置属性
layout (location = 1) in vec2 aTexCoord; // 纹理坐标属性

out vec2 texCoord;  // 传递给片段着色器的纹理坐标

void main() {
    gl_Position = vec4(aPos, 1.0);  // 设置顶点最终位置
    texCoord = aTexCoord;           // 传递纹理坐标
}
