#version 330 core

uniform sampler2D tex;
uniform bool zflag;
uniform bool gflag;
uniform bool tflag;
uniform vec3 light;
uniform vec3 ambient;
uniform vec3 diffuse;
uniform vec3 specular;
uniform float gloss;
in vec3 vposition;
in vec3 vnormal;
in vec2 vtexcoord;
out vec4 FragColor;

void main()
{
  if (zflag) {
    if (gflag)
      FragColor = vec4(diffuse * 20.0 * (1.0 - gl_FragCoord.z), 1.0);
    else
      FragColor = vec4(diffuse * (2.0 + 0.5 * vposition.z), 1.0);
  } else if (gflag) {
    if (tflag) {
      vec3 tex_color = texture(tex, vtexcoord).xyz;
      FragColor = vec4(vposition * tex_color + vnormal, 1.0);
    } else {
      FragColor = vec4(vposition + vnormal, 1.0);
    }
  } else {
    vec3 normal = normalize(vnormal);
    float ld = max(dot(normal, light), 0.0);
    float ls = 0.0;
    if (ld > 0.0) {
      vec3 reflection = reflect(-light, normal);
      ls = pow(max(dot(reflection, normalize(-vposition)), 0.0), gloss);
    }
    if (tflag) {
      vec3 tex_color = texture(tex, vtexcoord).xyz;
      FragColor = vec4((ambient + ld * diffuse) * tex_color + ls * specular, 1.0);
    } else {
      FragColor = vec4(ambient + ld * diffuse + ls * specular, 1.0);
    }
  }
}
