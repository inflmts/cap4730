#version 330 core

uniform mat4 camera;
uniform mat4 transform;
layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 color;
out vec3 vertex_color;

void main()
{
  gl_Position = camera * (transform * vec4(pos.xyz, 1.0));
  vertex_color = color;
}
