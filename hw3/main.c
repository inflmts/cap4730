#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// template based on material from learnopengl.com
#include <GL/glew.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

typedef struct {
  float xx, xy, xz, xw, yx, yy, yz, yw, zx, zy, zz, zw, wx, wy, wz, ww;
} Mat4;

typedef struct {
  int num_vertices;
  float *vertices;
  GLuint vao, vbo;
  Mat4 transform;
} Mesh;

static int num_meshes = 1;
static Mesh meshes[2];
static int current_mesh_index;
static Mesh *current_mesh = &meshes[0];

static GLint camera_location;
static GLint transform_location;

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

static void load_mesh(Mesh *mesh, const char *filename)
{
  FILE *file = fopen(filename, "rb");

  if (!file) {
    perror(filename);
    exit(-1);
  }

  char line[1024];
  int position_count = 1;
  int position_cap = 8;
  int color_count = 1;
  int color_cap = 8;
  int vertex_count = 0;
  int vertex_cap = 0;
  float *positions = malloc(8 * 3 * sizeof(float));
  float *colors = malloc(8 * 3 * sizeof(float));
  float *vertices = NULL;

  colors[0] = colors[1] = colors[2] = 1.0f;

  while (fgets(line, sizeof(line), file)) {
    char *s = line;
    char *t;
    if (*s == 'f') {
      ++s;
      int count = 0;
      int i0, n0, i1, n1;
      while (1) {
        int i = strtol(s, &t, 0) * 3;
        if (s == t)
          break;
        s = t;
        int n = 0;
        if (*s == '/') {
          do ++s;
          while (*s && *s != '/');
          if (!*s)
            break;
          ++s;
          n = strtol(s, &t, 0) * 3;
          if (s == t)
            break;
          s = t;
        }
        if (count == 0) {
          i0 = i;
          n0 = n;
          count = 1;
        } else if (count == 1) {
          i1 = i;
          n1 = n;
          count = 2;
        } else {
          if ((vertex_count += 3) > vertex_cap) {
            vertex_cap = vertex_cap ? vertex_cap * 2 : 8;
            vertices = realloc(vertices, vertex_cap * 6 * sizeof(float));
          }
          float *p = &vertices[(vertex_count - 3) * 6];
          *(p++) = positions[i0];
          *(p++) = positions[i0 + 1];
          *(p++) = positions[i0 + 2];
          *(p++) = colors[n0];
          *(p++) = colors[n0 + 1];
          *(p++) = colors[n0 + 2];
          *(p++) = positions[i1];
          *(p++) = positions[i1 + 1];
          *(p++) = positions[i1 + 2];
          *(p++) = colors[n1];
          *(p++) = colors[n1 + 1];
          *(p++) = colors[n1 + 2];
          *(p++) = positions[i];
          *(p++) = positions[i + 1];
          *(p++) = positions[i + 2];
          *(p++) = colors[n];
          *(p++) = colors[n + 1];
          *p     = colors[n + 2];
          i1 = i;
          n1 = n;
        }
      }
    } else if (*s == 'v') {
      ++s;
      if (*s == ' ') {
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        float z = strtof(s, &s);
        if (++position_count > position_cap) {
          position_cap *= 2;
          positions = realloc(positions, position_cap * 3 * sizeof(float));
        }
        float *p = &positions[(position_count - 1) * 3];
        *(p++) = x;
        *(p++) = y;
        *p = z;
      } else if (*s == 'n') {
        ++s;
        float x = strtof(s, &s) * 0.5f + 0.5f;
        float y = strtof(s, &s) * 0.5f + 0.5f;
        float z = strtof(s, &s) * 0.5f + 0.5f;
        if (++color_count > color_cap) {
          color_cap *= 2;
          colors = realloc(colors, color_cap * 3 * sizeof(float));
        }
        float *p = &colors[(color_count - 1) * 3];
        *(p++) = x;
        *(p++) = y;
        *p = z;
      }
    }
  }

  free(positions);
  free(colors);

  fclose(file);

  mesh->num_vertices = vertex_count;
  mesh->vertices = vertices;
  mesh->transform = (Mat4){ 0.1f, 0, 0, 0, 0, 0.1f, 0, 0, 0, 0, 0.1f, 0, 0, 0, 0, 1 };
}

static void prepare_mesh(Mesh *mesh)
{
  glGenVertexArrays(1, &mesh->vao);
  glGenBuffers(1, &mesh->vbo);

  glBindVertexArray(mesh->vao);

  glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
  glBufferData(GL_ARRAY_BUFFER, mesh->num_vertices * 6 * sizeof(float), mesh->vertices, GL_STATIC_DRAW);

  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (float *)0);
  glEnableVertexAttribArray(0);

  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (float *)0 + 3);
  glEnableVertexAttribArray(1);
}

static void render_mesh(Mesh *mesh)
{
  glBindVertexArray(mesh->vao);
  // our matrices are in row-major order
  glUniformMatrix4fv(transform_location, 1, GL_TRUE, (const float *)&mesh->transform);
  glDrawArrays(GL_TRIANGLES, 0, mesh->num_vertices);
}

static void update_title(GLFWwindow *window)
{
  char buf[64];
  snprintf(buf, sizeof(buf), "OpenGL Viewer [selection: %d/%d]", current_mesh_index + 1, num_meshes);
  glfwSetWindowTitle(window, buf);
}

static void resize_callback(GLFWwindow* window, int width, int height)
{
  float camera[] = {
    1, 0, 0, 0,
    0, (float)width / height, 0, 0,
    0, 0, -0.1f, 0,
    0, 0, 0, 1
  };
  glUniformMatrix4fv(camera_location, 1, GL_FALSE, camera);
  glViewport(0, 0, width, height);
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
      update_title(window);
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

static void scale_current_mesh(float scale)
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
    scale_current_mesh(1.05f);
  if (glfwGetKey(window, GLFW_KEY_O))
    scale_current_mesh(1.0f / 1.05f);
  if (num_meshes >= 2 && glfwGetKey(window, GLFW_KEY_SPACE))
    helicopter(0.1f);
  if (num_meshes >= 2 && glfwGetKey(window, GLFW_KEY_BACKSPACE))
    helicopter(-0.1f);
}

int main(int argc, char **argv)
{
  const char *filename1 = "cow.obj";
  const char *filename2 = NULL;

  if (argc > 1)
    filename1 = argv[1];

  if (argc > 2)
    filename2 = argv[2];

  load_mesh(&meshes[0], filename1);

  if (filename2) {
    ++num_meshes;
    load_mesh(&meshes[1], filename2);
  }

  glfwInit();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHintString(GLFW_WAYLAND_APP_ID, "cap4730-hw3");

  GLFWwindow* window = glfwCreateWindow(800, 600, "OpenGL Viewer", NULL, NULL);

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

  // this is required before updating uniforms
  glUseProgram(program);

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);

  camera_location = glGetUniformLocation(program, "camera");
  transform_location = glGetUniformLocation(program, "transform");

  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  resize_callback(window, width, height);

  for (int i = 0; i < num_meshes; ++i)
    prepare_mesh(&meshes[i]);

  update_title(window);

  // main loop
  // ---------

  while (!glfwWindowShouldClose(window))
  {
    process_input(window);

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
