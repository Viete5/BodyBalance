#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec4 color;
uniform vec4 camera;
out vec4 vertexColor;
void main() {
    gl_Position = vec4((position - camera.xy) * camera.zw, 0.0, 1.0);
    vertexColor = color;
}
