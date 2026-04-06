#version 330 core

#define VERTEX @
#if VERTEX
#define pass out
#else
#define pass in
#endif

uniform mat4 proj;
uniform mat4 camera;
uniform mat4 transform;
uniform sampler2D tex;
uniform bool zflag;
uniform bool gflag;
uniform bool tflag;
uniform vec3 light;
uniform vec3 ambient;
uniform vec3 diffuse;
uniform vec3 specular;
uniform float gloss;
uniform float intensity;
pass vec3 vposition;
pass vec3 vnormal;
pass vec2 vtexcoord;

void lighting(in vec3 p, in vec3 n, out vec3 color1, out vec3 color2)
{
  vec3 l = vec3(camera * vec4(light, 1.0)) - p;
  float ll = dot(l, l);
  l = l / sqrt(ll);
  float ld = max(dot(n, l), 0.0);
  float ls = 0.0;
  if (ld > 0.0) {
    ld = intensity * ld / (ll + 1.0);
    vec3 r = reflect(l, n);
    ls = intensity * pow(max(dot(r, normalize(p)), 0.0), gloss) / (ll + 1.0);
  }
  color1 = ambient + ld * diffuse;
  color2 = ls * specular;
}

#if VERTEX

layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec2 texcoord;

void main()
{
  vec3 p = vec3(camera * transform * vec4(position, 1.0));
  vec3 n = mat3(camera) * mat3(transform) * normal;
  gl_Position = proj * vec4(p, 1.0);
  if (zflag) {
    if (!gflag)
      vposition = p;
  } else if (gflag) {
    lighting(p, n, vposition, vnormal);
  } else {
    vposition = p;
    vnormal = n;
  }
  vtexcoord = texcoord;
}

#else

out vec4 FragColor;

void main()
{
  if (zflag) {
    if (gflag)
      FragColor = vec4(diffuse * 200.0 * (1.0 - gl_FragCoord.z), 1.0);
    else
      FragColor = vec4(diffuse * (1.0 + 0.1 * vposition.z), 1.0);
  } else {
    vec3 color1, color2;
    if (gflag) {
      color1 = vposition;
      color2 = vnormal;
    } else {
      lighting(vposition, normalize(vnormal), color1, color2);
    }
    if (tflag)
      FragColor = vec4(color1 + color2, 1.0);
    else
      FragColor = vec4(color1 * texture(tex, vtexcoord).xyz + color2, 1.0);
  }
}

#endif
