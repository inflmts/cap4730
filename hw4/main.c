#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// template based on material from learnopengl.com
#include <GL/glew.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define PI 3.14159265358979323846

typedef struct {
  float xx, xy, xz, xw, yx, yy, yz, yw, zx, zy, zz, zw, wx, wy, wz, ww;
} Mat4;

typedef struct {
  float x, y, z;
} Vec3;

typedef struct {
  float x, y;
} Vec2;

typedef struct {
  Vec3 position;
  Vec3 normal;
  Vec3 flat;
  Vec2 texcoord;
} Vertex;

typedef struct {
  Vertex vertices[3];
} Triangle;

typedef struct {
  int num_vertices;
  Vertex *vertices;
  GLuint vaos[2], vbo;
  Mat4 transform;
} Mesh;

static int flat;
static int zflag;
static int gflag;
static int tflag;
static float depth = 1.25f;
static int num_meshes = 1;
static Mesh *meshes;
static int current_mesh_index;
static Mesh *current_mesh;

static GLint proj_location;
static GLint transform_location;
static GLint tex_location;
static GLint zflag_location;
static GLint gflag_location;
static GLint tflag_location;
static GLint light_location;
static GLint ambient_location;
static GLint diffuse_location;
static GLint specular_location;
static GLint gloss_location;

static void mat4_multiply(Mat4 *dest, const Mat4 *a, const Mat4 *b)
{
  dest->xx = a->xx*b->xx + a->xy*b->yx + a->xz*b->zx + a->xw*b->wx;
  dest->xy = a->xx*b->xy + a->xy*b->yy + a->xz*b->zy + a->xw*b->wy;
  dest->xz = a->xx*b->xz + a->xy*b->yz + a->xz*b->zz + a->xw*b->wz;
  dest->xw = a->xx*b->xw + a->xy*b->yw + a->xz*b->zw + a->xw*b->ww;
  dest->yx = a->yx*b->xx + a->yy*b->yx + a->yz*b->zx + a->yw*b->wx;
  dest->yy = a->yx*b->xy + a->yy*b->yy + a->yz*b->zy + a->yw*b->wy;
  dest->yz = a->yx*b->xz + a->yy*b->yz + a->yz*b->zz + a->yw*b->wz;
  dest->yw = a->yx*b->xw + a->yy*b->yw + a->yz*b->zw + a->yw*b->ww;
  dest->zx = a->zx*b->xx + a->zy*b->yx + a->zz*b->zx + a->zw*b->wx;
  dest->zy = a->zx*b->xy + a->zy*b->yy + a->zz*b->zy + a->zw*b->wy;
  dest->zz = a->zx*b->xz + a->zy*b->yz + a->zz*b->zz + a->zw*b->wz;
  dest->zw = a->zx*b->xw + a->zy*b->yw + a->zz*b->zw + a->zw*b->ww;
  dest->wx = a->wx*b->xx + a->wy*b->yx + a->wz*b->zx + a->ww*b->wx;
  dest->wy = a->wx*b->xy + a->wy*b->yy + a->wz*b->zy + a->ww*b->wy;
  dest->wz = a->wx*b->xz + a->wy*b->yz + a->wz*b->zz + a->ww*b->wz;
  dest->ww = a->wx*b->xw + a->wy*b->yw + a->wz*b->zw + a->ww*b->ww;
}

static void mat4_multiply_by(Mat4 *dest, const Mat4 *a)
{
  Mat4 tmp;
  mat4_multiply(&tmp, a, dest);
  *dest = tmp;
}

static void mat4_multiply3(Mat4 *dest, const Mat4 *a, const Mat4 *b)
{
  dest->xx = a->xx*b->xx + a->xy*b->yx + a->xz*b->zx + a->xw*b->wx;
  dest->xy = a->xx*b->xy + a->xy*b->yy + a->xz*b->zy + a->xw*b->wy;
  dest->xz = a->xx*b->xz + a->xy*b->yz + a->xz*b->zz + a->xw*b->wz;
  dest->xw = b->xw;
  dest->yx = a->yx*b->xx + a->yy*b->yx + a->yz*b->zx + a->yw*b->wx;
  dest->yy = a->yx*b->xy + a->yy*b->yy + a->yz*b->zy + a->yw*b->wy;
  dest->yz = a->yx*b->xz + a->yy*b->yz + a->yz*b->zz + a->yw*b->wz;
  dest->yw = b->yw;
  dest->zx = a->zx*b->xx + a->zy*b->yx + a->zz*b->zx + a->zw*b->wx;
  dest->zy = a->zx*b->xy + a->zy*b->yy + a->zz*b->zy + a->zw*b->wy;
  dest->zz = a->zx*b->xz + a->zy*b->yz + a->zz*b->zz + a->zw*b->wz;
  dest->zw = b->zw;
  dest->wx = a->wx*b->xx + a->wy*b->yx + a->wz*b->zx + a->ww*b->wx;
  dest->wy = a->wx*b->xy + a->wy*b->yy + a->wz*b->zy + a->ww*b->wy;
  dest->wz = a->wx*b->xz + a->wy*b->yz + a->wz*b->zz + a->ww*b->wz;
  dest->ww = b->ww;
}

static void mat4_multiply3_by(Mat4 *dest, const Mat4 *a)
{
  Mat4 tmp;
  mat4_multiply3(&tmp, a, dest);
  *dest = tmp;
}

#define vec3_component_op(a, op, b) (Vec3){ (a).x op (b).x, (a).y op (b).y, (a).z op (b).z }

static void cross(Vec3 *dest, const Vec3 *a, const Vec3 *b)
{
  dest->x = a->y * b->z - a->z * b->y;
  dest->y = a->z * b->x - a->x * b->z;
  dest->z = a->x * b->y - a->y * b->x;
}

static GLuint compile_shader(const char *filename, GLenum type)
{
  FILE *file = fopen(filename, "rb");
  fseek(file, 0, SEEK_END);

  int size = ftell(file);
  if (size == -1) {
    perror("ftell");
    exit(-1);
  }

  char *source = malloc(size);
  if (!source) {
    perror("malloc");
    exit(-1);
  }

  fseek(file, 0, SEEK_SET);
  fread(source, 1, size, file);
  fclose(file);

  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, (const char **)&source, &size);
  glCompileShader(shader);

  free(source);

  int success;
  char infoLog[512];
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

  if (!success) {
    glGetShaderInfoLog(shader, 512, NULL, infoLog);
    printf("Failed to compile '%s':\n%s", filename, infoLog);
    exit(-1);
  }

  return shader;
}

static GLuint compile_program(GLuint vertex_shader, GLuint fragment_shader)
{
  int success;
  char infoLog[512];

  GLuint program = glCreateProgram();
  glAttachShader(program, vertex_shader);
  glAttachShader(program, fragment_shader);
  glLinkProgram(program);
  glGetProgramiv(program, GL_LINK_STATUS, &success);

  if (!success) {
    glGetProgramInfoLog(program, 512, NULL, infoLog);
    printf("Failed to link shader program:\n%s", infoLog);
    exit(-1);
  }

  return program;
}

#define Array(T) struct { int size; int capacity; T *items; }

#define append(arr) (typeof((arr)->items))append_impl(arr, sizeof(*(arr)->items))

static void *append_impl(void *arr, int size)
{
  Array(void) *a = arr;
  if (a->size == a->capacity) {
    a->capacity = a->capacity ? a->capacity * 2 : 8;
    a->items = realloc(a->items, a->capacity * size);
  }
  return (char *)a->items + (a->size++) * size;
}

static void load_mesh(Mesh *mesh, const char *filename)
{
  FILE *file = fopen(filename, "rb");

  if (!file) {
    perror(filename);
    exit(-1);
  }

  char line[1024];
  Array(Vec3) positions = {0};
  Array(Vec3) normals = {0};
  Array(Vec2) texcoords = {0};
  Array(Triangle) triangles = {0};
  float min_x = HUGE_VALF, max_x = -HUGE_VALF;
  float min_y = HUGE_VALF, max_y = -HUGE_VALF;
  float min_z = HUGE_VALF, max_z = -HUGE_VALF;

  while (fgets(line, sizeof(line), file)) {
    char *s = line;
    char *e;
    if (*s == 'f') {
      ++s;
      int count = 0;
      int force_flat = 0;
      Vertex v0, v1;
      while (1) {
        Vertex v2 = {0};
        int p = strtol(s, &e, 0) - 1;
        if (s == e)
          break;
        s = e;
        v2.position = positions.items[p];
        float u = v2.position.x * 4.0f;
        float v = v2.position.y * 4.0f;
        v2.texcoord = (Vec2){ u, v };
        if (*s == '/') {
          do ++s;
          while (*s != '/');
          ++s;
          int n = strtol(s, &e, 0) - 1;
          if (s == e)
            break;
          s = e;
          v2.normal = normals.items[n];
        } else {
          force_flat = 1;
        }
        if (count == 0) {
          v0 = v2;
          count = 1;
        } else if (count == 1) {
          v1 = v2;
          count = 2;
        } else {
          Vec3 d1 = vec3_component_op(v1.position, -, v0.position);
          Vec3 d2 = vec3_component_op(v2.position, -, v0.position);
          Vec3 flat;
          cross(&flat, &d1, &d2);
          float invlen = 1.0f / sqrtf(flat.x * flat.x + flat.y * flat.y + flat.z * flat.z);
          flat.x *= invlen;
          flat.y *= invlen;
          flat.z *= invlen;
          v0.flat = flat;
          v1.flat = flat;
          v2.flat = flat;
          if (force_flat) {
            v0.normal = flat;
            v1.normal = flat;
            v2.normal = flat;
          }
          *append(&triangles) = (Triangle){{ v0, v1, v2 }};
          v1 = v2;
        }
      }
    } else if (*s == 'v') {
      ++s;
      if (*s == ' ') {
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        float z = strtof(s, &s);
        Vec3 *p = append(&positions);
        p->x = x;
        p->y = y;
        p->z = z;
        if (x < min_x) min_x = x;
        else if (x > max_x) max_x = x;
        if (y < min_y) min_y = y;
        else if (y > max_y) max_y = y;
        if (z < min_z) min_z = z;
        else if (z > max_z) max_z = z;
      } else if (*s == 'n') {
        ++s;
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        float z = strtof(s, &s);
        Vec3 *n = append(&normals);
        n->x = x;
        n->y = y;
        n->z = z;
      } else if (*s == 't') {
        ++s;
        float x = strtof(s, &s) * 10.0f;
        float y = strtof(s, &s) * 10.0f;
        Vec2 *t = append(&texcoords);
        t->x = x;
        t->y = y;
      }
    }
  }

  free(positions.items);
  free(normals.items);
  free(texcoords.items);

  fclose(file);

  mesh->num_vertices = triangles.size * 3;
  mesh->vertices = (Vertex *)triangles.items;
  mesh->transform = (Mat4){ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, -3, 0, 0, 0, 1 };

  float cx = (min_x + max_x) * 0.5f;
  float cy = (min_y + max_y) * 0.5f;
  float cz = (min_z + max_z) * 0.5f;
  float scale = 2.0f / fmax(max_x - min_x, fmax(max_y - min_y, max_z - min_z));

  for (int i = 0; i < mesh->num_vertices; ++i) {
    Vertex *v = &mesh->vertices[i];
    v->position.x = (v->position.x - cx) * scale;
    v->position.y = (v->position.y - cy) * scale;
    v->position.z = (v->position.z - cz) * scale;
    v->texcoord.x *= scale;
    v->texcoord.y *= scale;
  }
}

static void prepare_mesh(Mesh *mesh)
{
  glGenVertexArrays(2, mesh->vaos);
  glGenBuffers(1, &mesh->vbo);

  glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
  glBufferData(GL_ARRAY_BUFFER, mesh->num_vertices * sizeof(Vertex), mesh->vertices, GL_STATIC_DRAW);

  glBindVertexArray(mesh->vaos[0]);

  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, texcoord));
  glEnableVertexAttribArray(2);

  glBindVertexArray(mesh->vaos[1]);

  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, flat));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, texcoord));
  glEnableVertexAttribArray(2);
}

static void render_mesh(Mesh *mesh)
{
  glBindVertexArray(mesh->vaos[flat]);
  // our matrices are in row-major order
  glUniformMatrix4fv(transform_location, 1, GL_TRUE, (const float *)&mesh->transform);
  if (mesh == current_mesh) {
    glUniform3f(ambient_location, 0.0f, 0.1f, 0.4f);
    glUniform3f(diffuse_location, 0.0f, 0.1f, 0.4f);
    glUniform3f(specular_location, 1.0f, 1.0f, 1.0f);
    glUniform1f(gloss_location, flat ? 4.0f : 16.0f);
  } else {
    glUniform3f(ambient_location, 0.2f, 0.2f, 0.2f);
    glUniform3f(diffuse_location, 0.4f, 0.4f, 0.4f);
    glUniform3f(specular_location, 0.5f, 0.5f, 0.5f);
    glUniform1f(gloss_location, 2.0f);
  }
  glDrawArrays(GL_TRIANGLES, 0, mesh->num_vertices);
}

static void resize_callback(GLFWwindow* window, int width, int height)
{
  float near = -0.1f;
  float far = -10.0f;
  float proj[] = {
    depth, 0, 0, 0,
    0, depth * width / height, 0, 0,
    0, 0, (far + near) / (near - far), 2.0f * far * near / (far - near),
    0, 0, -1, 0
  };
  glUniformMatrix4fv(proj_location, 1, GL_TRUE, proj);
  glViewport(0, 0, width, height);
}

static void update_proj(GLFWwindow* window)
{
  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  resize_callback(window, width, height);
}

static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mods)
{
  if (action == GLFW_PRESS) {
    if (key == GLFW_KEY_ESCAPE || key == GLFW_KEY_Q) {
      glfwSetWindowShouldClose(window, 1);
    } else if (key == GLFW_KEY_TAB) {
      if (++current_mesh_index == num_meshes)
        current_mesh_index = 0;
      current_mesh = &meshes[current_mesh_index];
    } else if (key == GLFW_KEY_F) {
      flat = !flat;
    } else if (key == GLFW_KEY_G) {
      gflag = !gflag;
      glUniform1i(gflag_location, gflag);
    } else if (key == GLFW_KEY_Y) {
      zflag = !zflag;
      glUniform1i(zflag_location, zflag);
    } else if (key == GLFW_KEY_T) {
      tflag = !tflag;
      glUniform1i(tflag_location, tflag);
    } else if (key == GLFW_KEY_0) {
      depth = 1.25f;
      update_proj(window);
    } else if (key == GLFW_KEY_MINUS) {
      depth -= 0.125f;
      update_proj(window);
    } else if (key == GLFW_KEY_EQUAL) {
      depth += 0.125f;
      update_proj(window);
    }
  }
}

static void rotate_x(float angle)
{
  float s = sinf(angle);
  float c = cosf(angle);
  Mat4 matrix = {
    1, 0, 0, 0,
    0, c, -s, 0,
    0, s, c, 0,
    0, 0, 0, 1
  };
  mat4_multiply3_by(&current_mesh->transform, &matrix);
}

static void rotate_y(float angle)
{
  float s = sinf(angle);
  float c = cosf(angle);
  Mat4 matrix = {
    c, 0, s, 0,
    0, 1, 0, 0,
    -s, 0, c, 0,
    0, 0, 0, 1
  };
  mat4_multiply3_by(&current_mesh->transform, &matrix);
}

static void rotate_z(float angle)
{
  float s = sinf(angle);
  float c = cosf(angle);
  Mat4 matrix = {
    c, -s, 0, 0,
    s, c, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1
  };
  mat4_multiply3_by(&current_mesh->transform, &matrix);
}

static void magnify(float scale)
{
  Mat4 matrix = {
    scale, 0, 0, 0,
    0, scale, 0, 0,
    0, 0, scale, 0,
    0, 0, 0, 1
  };
  mat4_multiply3_by(&current_mesh->transform, &matrix);
}

static void helicopter(float angle)
{
  float x0 = meshes[0].transform.xw;
  float y0 = meshes[0].transform.yw;
  float z0 = meshes[0].transform.zw;
  float x1 = meshes[1].transform.xw;
  float y1 = meshes[1].transform.yw;
  float z1 = meshes[1].transform.zw;
  float dx = x1 - x0;
  float dy = y1 - y0;
  float dz = z1 - z0;

  if (!dx && !dy && !dz)
    return;

  float s = sinf(angle);
  float c = cosf(angle);
  float h = hypotf(dx, dz);
  float k = hypotf(h, dy);

  Mat4 m0;
  Mat4 m1 = {
    1, 0, 0, -x0,
    0, 1, 0, -y0,
    0, 0, 1, -z0,
    0, 0, 0, 1
  };
  Mat4 m2 = {
    dx/h, 0, dz/h, 0,
    0, 1, 0, 0,
    -dz/h, 0, dx/h, 0,
    0, 0, 0, 1
  };
  Mat4 m3 = {
    h/k, dy/k, 0, 0,
    -dy/k, h/k, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1
  };
  Mat4 m4 = {
    1, 0, 0, 0,
    0, c, -s, 0,
    0, s, c, 0,
    0, 0, 0, 1
  };
  Mat4 m5 = {
    h/k, -dy/k, 0, 0,
    dy/k, h/k, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1
  };
  Mat4 m6 = {
    dx/h, 0, -dz/h, 0,
    0, 1, 0, 0,
    dz/h, 0, dx/h, 0,
    0, 0, 0, 1
  };
  Mat4 m7 = {
    1, 0, 0, x0,
    0, 1, 0, y0,
    0, 0, 1, z0,
    0, 0, 0, 1
  };

  mat4_multiply(&m0, &m2, &m1);
  mat4_multiply(&m1, &m3, &m0);
  mat4_multiply(&m0, &m4, &m1);
  mat4_multiply(&m1, &m5, &m0);
  mat4_multiply(&m0, &m6, &m1);
  mat4_multiply(&m1, &m7, &m0);

  for (int i = 0; i < num_meshes; ++i)
    mat4_multiply_by(&meshes[i].transform, &m1);
}

static void process_input(GLFWwindow *window)
{
  if (!current_mesh)
    return;
  if (glfwGetKey(window, GLFW_KEY_A))
    current_mesh->transform.xw -= 0.02f;
  if (glfwGetKey(window, GLFW_KEY_D))
    current_mesh->transform.xw += 0.02f;
  if (glfwGetKey(window, GLFW_KEY_S))
    current_mesh->transform.yw -= 0.02f;
  if (glfwGetKey(window, GLFW_KEY_W))
    current_mesh->transform.yw += 0.02f;
  if (glfwGetKey(window, GLFW_KEY_Z))
    current_mesh->transform.zw += 0.02f;
  if (glfwGetKey(window, GLFW_KEY_X))
    current_mesh->transform.zw -= 0.02f;
  if (glfwGetKey(window, GLFW_KEY_DOWN))
    rotate_x(0.1f);
  if (glfwGetKey(window, GLFW_KEY_UP))
    rotate_x(-0.1f);
  if (glfwGetKey(window, GLFW_KEY_RIGHT))
    rotate_y(0.1f);
  if (glfwGetKey(window, GLFW_KEY_LEFT))
    rotate_y(-0.1f);
  if (glfwGetKey(window, GLFW_KEY_LEFT_BRACKET))
    rotate_z(0.1f);
  if (glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET))
    rotate_z(-0.1f);
  if (glfwGetKey(window, GLFW_KEY_I))
    magnify(1.1f);
  if (glfwGetKey(window, GLFW_KEY_O))
    magnify(1.0f / 1.1f);
  if (num_meshes >= 2 && glfwGetKey(window, GLFW_KEY_SPACE))
    helicopter(0.1f);
  if (num_meshes >= 2 && glfwGetKey(window, GLFW_KEY_BACKSPACE))
    helicopter(-0.1f);
}

int main(int argc, const char **argv)
{
  static const char *default_filenames[] = { "cow.obj" };
  const char **filenames = default_filenames;

  if (argc > 1) {
    num_meshes = argc - 1;
    filenames = argv + 1;
  }

  meshes = malloc(num_meshes * sizeof(Mesh));
  current_mesh = &meshes[0];

  for (int i = 0; i < num_meshes; ++i)
    load_mesh(&meshes[i], filenames[i]);

  glfwInit();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHintString(GLFW_WAYLAND_APP_ID, "model-viewer");

  GLFWwindow* window = glfwCreateWindow(800, 600, "Model Viewer", NULL, NULL);

  if (!window) {
    printf("Failed to create GLFW window\n");
    return -1;
  }

  glfwMakeContextCurrent(window);
  glfwSetFramebufferSizeCallback(window, resize_callback);
  glfwSetKeyCallback(window, key_callback);

  glewInit();

  GLuint vertex_shader = compile_shader("vertex.glsl", GL_VERTEX_SHADER);
  GLuint fragment_shader = compile_shader("fragment.glsl", GL_FRAGMENT_SHADER);
  GLuint program = compile_program(vertex_shader, fragment_shader);

  glDeleteShader(vertex_shader);
  glDeleteShader(fragment_shader);

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);

  // this is required before updating uniforms
  glUseProgram(program);

  proj_location = glGetUniformLocation(program, "proj");
  transform_location = glGetUniformLocation(program, "transform");
  tex_location = glGetUniformLocation(program, "tex");
  zflag_location = glGetUniformLocation(program, "zflag");
  gflag_location = glGetUniformLocation(program, "gflag");
  tflag_location = glGetUniformLocation(program, "tflag");
  light_location = glGetUniformLocation(program, "light");
  ambient_location = glGetUniformLocation(program, "ambient");
  diffuse_location = glGetUniformLocation(program, "diffuse");
  specular_location = glGetUniformLocation(program, "specular");
  gloss_location = glGetUniformLocation(program, "gloss");

  update_proj(window);

  for (int i = 0; i < num_meshes; ++i)
    prepare_mesh(&meshes[i]);

  glUniform3f(light_location, 0.6f, 0.0f, 0.8f);

  // texture
  // -------

  static const float checkerboard[] = {
    1, 1, 1, .8, .8, .8,
    .8, .8, .8, 1, 1, 1
  };

  GLuint tex;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 2, 2, 0, GL_RGB, GL_FLOAT, checkerboard);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glGenerateMipmap(GL_TEXTURE_2D);
  glUniform1i(tex_location, 0);
  //glActiveTexture(GL_TEXTURE0);
  //glBindTexture(GL_TEXTURE_2D, tex);

  // main loop
  // ---------

  while (!glfwWindowShouldClose(window))
  {
    process_input(window);

    if (gflag)
      glClearColor(0.3f, 0.3f, 0.2f, 1.0f);
    else
      glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    for (int i = 0; i < num_meshes; ++i)
      render_mesh(&meshes[i]);

    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  // Just let the program exit.
  // None of the error-handling paths clean things up properly anyway.

  glfwTerminate();

  return 0;
}
