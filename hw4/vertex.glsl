#version 330 core

uniform mat4 proj;
uniform mat4 transform;
uniform bool zflag;
uniform bool gflag;
uniform bool tflag;
uniform vec3 light;
uniform vec3 ambient;
uniform vec3 diffuse;
uniform vec3 specular;
uniform float gloss;
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec2 texcoord;
out vec3 vposition;
out vec3 vnormal;
out vec2 vtexcoord;

void main()
{
  vec4 world_position = transform * vec4(position, 1.0);
  vec3 world_normal = mat3(transform) * normal;
  gl_Position = proj * world_position;
  if (zflag) {
    if (!gflag)
      vposition = world_position.xyz;
  } else if (gflag) {
    vec3 normal = normalize(world_normal);
    float ld = max(dot(normal, light), 0.0);
    float ls = 0.0;
    if (ld > 0.0) {
      vec3 reflection = reflect(-light, normal);
      ls = pow(max(dot(reflection, normalize(vec3(-world_position))), 0.0), gloss);
    }
    vposition = ambient + ld * diffuse;
    vnormal = ls * specular;
  } else {
    vposition = world_position.xyz;
    vnormal = world_normal;
  }
  vtexcoord = texcoord;
}
