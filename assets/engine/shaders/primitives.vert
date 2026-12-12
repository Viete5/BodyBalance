#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec4 color;
layout(location = 2) in float pointSize;
uniform vec4 camera;
out vec4 vertexColor;
void main() {
    gl_Position = vec4((position - camera.xy) * camera.zw, 0.0, 1.0);
    gl_PointSize = pointSize;
    vertexColor = color;
}
