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
  Vec3 ambient;
  Vec3 diffuse;
} Mesh;

static const float cam_move_accel = 50.0f;
static const float cam_move_drag = 5.0f;
static const float cam_turn_accel = 20.0f;
static const float cam_turn_drag = 6.0f;
static const float rotate_vel = 1.0f;
static const float near = -0.01f;
static const float far = -20.0f;
static const float depth_vel = 1.0f;

#define MAX_MESHES 8
#define DEFAULT_NUM_MESHES 4

static const char *filenames[MAX_MESHES] = {
  "cow.obj",
  "venus.obj",
  "pawn.obj",
  "flowers.obj"
};

Mesh cage = {
  .transform = { 1, 0, 0, 0, 0, 1, 0, 5, 0, 0, 1, 0, 0, 0, 0, 1 },
  .ambient = { 0.1f, 0.1f, 0.1f },
  .diffuse = { 0.4f, 0.4f, 0.4f }
};

static int flat;
static int zflag;
static int gflag;
static int tflag;
static float depth = 1.2f;
static int num_meshes;
static Mesh meshes[MAX_MESHES];
static int current_mesh_index;
static Mesh *current_mesh = &meshes[0];

static int proj_update = 1;
static float cam_x, cam_y = 1.0f, cam_z;
static float cam_h, cam_v;
static float cam_vx, cam_vy, cam_vz, cam_vh, cam_vv;

static GLint proj_location;
static GLint camera_location;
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
static GLint intensity_location;

#define vec3_component_op(a, op, b) (Vec3){ (a).x op (b).x, (a).y op (b).y, (a).z op (b).z }

static Vec3 cross(const Vec3 *a, const Vec3 *b)
{
  return (Vec3) {
    a->y * b->z - a->z * b->y,
    a->z * b->x - a->x * b->z,
    a->x * b->y - a->y * b->x
  };
}

static GLuint compile_shader(const char *source, int size, GLenum type)
{
  int success;
  char buf[2048];

  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, &size);
  glCompileShader(shader);
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

  if (!success) {
    const char *name = type == GL_VERTEX_SHADER ? "vertex" : "fragment";
    glGetShaderInfoLog(shader, sizeof(buf), NULL, buf);
    printf("Failed to compile %s shader:\n%s", name, buf);
    exit(-1);
  }

  return shader;
}

static GLuint compile_program(const char *filename)
{
  int success;
  char buf[2048];

  FILE *file = fopen(filename, "rb");

  if (!file) {
    perror(filename);
    exit(-1);
  }

  int size = fread(buf, 1, sizeof(buf), file);
  fclose(file);

  char *define = memchr(buf, '@', size);
  *define = '1'; GLuint vertex_shader = compile_shader(buf, size, GL_VERTEX_SHADER);
  *define = '0'; GLuint fragment_shader = compile_shader(buf, size, GL_FRAGMENT_SHADER);

  GLuint program = glCreateProgram();
  glAttachShader(program, vertex_shader);
  glAttachShader(program, fragment_shader);
  glLinkProgram(program);
  glGetProgramiv(program, GL_LINK_STATUS, &success);

  if (!success) {
    glGetProgramInfoLog(program, sizeof(buf), NULL, buf);
    printf("Failed to link shader program:\n%s", buf);
    exit(-1);
  }

  return program;
}

#define Array(T) struct { int size; int capacity; T *items; }

#define array_append(arr) (typeof((arr)->items))array_append_impl(arr, sizeof(*(arr)->items))

static void *array_append_impl(void *arr, int size)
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

  while (fgets(line, sizeof(line), file)) {
    char *s = line;
    char *e;
    if (*s == 'f') {
      ++s;
      int count = 0;
      int force_flat = 0;
      int i;
      Vertex v0, v1;
      while (1) {
        Vertex v2 = {0};
        i = strtol(s, &e, 0) - 1;
        if (s == e)
          break;
        s = e;
        v2.position = positions.items[i];
        if (*s == '/') {
          ++s;
          if (*s != '/') {
            i = strtol(s, &e, 0) - 1;
            s = e;
            v2.texcoord = texcoords.items[i];
          }
          if (*s == '/') {
            ++s;
            i = strtol(s, &e, 0) - 1;
            s = e;
            v2.normal = normals.items[i];
          } else {
            force_flat = 1;
          }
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
          Vec3 flat = cross(&d1, &d2);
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
          *array_append(&triangles) = (Triangle){{ v0, v1, v2 }};
          v1 = v2;
        }
      }
    } else if (*s == 'v') {
      ++s;
      if (*s == ' ') {
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        float z = strtof(s, &s);
        Vec3 *p = array_append(&positions);
        p->x = x;
        p->y = y;
        p->z = z;
      } else if (*s == 'n') {
        ++s;
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        float z = strtof(s, &s);
        Vec3 *n = array_append(&normals);
        n->x = x;
        n->y = y;
        n->z = z;
      } else if (*s == 't') {
        ++s;
        float x = strtof(s, &s);
        float y = strtof(s, &s);
        Vec2 *t = array_append(&texcoords);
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
}

static void normalize_mesh(Mesh *mesh)
{
  float min_x = HUGE_VALF, max_x = -HUGE_VALF;
  float min_y = HUGE_VALF, max_y = -HUGE_VALF;
  float min_z = HUGE_VALF, max_z = -HUGE_VALF;

  for (int i = 0; i < mesh->num_vertices; ++i) {
    Vec3 *pos = &mesh->vertices[i].position;
    if (pos->x < min_x) min_x = pos->x;
    else if (pos->x > max_x) max_x = pos->x;
    if (pos->y < min_y) min_y = pos->y;
    else if (pos->y > max_y) max_y = pos->y;
    if (pos->z < min_z) min_z = pos->z;
    else if (pos->z > max_z) max_z = pos->z;
  }

  float cx = (min_x + max_x) * 0.5f;
  float cz = (min_z + max_z) * 0.5f;
  float scale = 2.0f / fmax(max_x - min_x, fmax(max_y - min_y, max_z - min_z));

  for (int i = 0; i < mesh->num_vertices; ++i) {
    Vec3 *v = &mesh->vertices[i].position;
    v->x = (v->x - cx) * scale;
    v->y = (v->y - min_y) * scale;
    v->z = (v->z - cz) * scale;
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
    glUniform1f(gloss_location, flat ? 4.0f : 16.0f);
  } else {
    glUniform3f(ambient_location, mesh->ambient.x, mesh->ambient.y, mesh->ambient.z);
    glUniform3f(diffuse_location, mesh->diffuse.x, mesh->diffuse.y, mesh->diffuse.z);
    glUniform1f(gloss_location, 16.0f);
  }
  glDrawArrays(GL_TRIANGLES, 0, mesh->num_vertices);
}

static void rotate_mesh(Mesh *mesh, float angle)
{
  float c = cosf(angle), s = sinf(angle);
  float xx = mesh->transform.xx * c - mesh->transform.zx * s;
  float xy = mesh->transform.xy * c - mesh->transform.zy * s;
  float xz = mesh->transform.xz * c - mesh->transform.zz * s;
  float zx = mesh->transform.xx * s + mesh->transform.zx * c;
  float zy = mesh->transform.xy * s + mesh->transform.zy * c;
  float zz = mesh->transform.xz * s + mesh->transform.zz * c;
  mesh->transform.xx = xx;
  mesh->transform.xy = xy;
  mesh->transform.xz = xz;
  mesh->transform.zx = zx;
  mesh->transform.zy = zy;
  mesh->transform.zz = zz;
}

static void resize_callback(GLFWwindow* window, int width, int height)
{
  proj_update = 1;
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
      proj_update = 1;
    }
  }
}

static void process_input(GLFWwindow *window, float dt)
{
#define ALT(accel) (PRESSED(LEFT_ALT) ? 0.125f * (accel) : (accel))
#define PRESSED(key) glfwGetKey(window, GLFW_KEY_ ## key)
  float dv;
  if (PRESSED(A)) dv = ALT(cam_move_accel) * dt, cam_vx -= dv * cosf(cam_h), cam_vz += dv * sinf(cam_h);
  if (PRESSED(D)) dv = ALT(cam_move_accel) * dt, cam_vx += dv * cosf(cam_h), cam_vz -= dv * sinf(cam_h);
  if (PRESSED(W)) dv = ALT(cam_move_accel) * dt, cam_vz -= dv * cosf(cam_h), cam_vx -= dv * sinf(cam_h);
  if (PRESSED(S)) dv = ALT(cam_move_accel) * dt, cam_vz += dv * cosf(cam_h), cam_vx += dv * sinf(cam_h);
  if (PRESSED(LEFT_SHIFT))  cam_vy -= ALT(cam_move_accel) * dt;
  if (PRESSED(SPACE))       cam_vy += ALT(cam_move_accel) * dt;
  if (PRESSED(RIGHT))       cam_vh -= ALT(cam_turn_accel) * dt;
  if (PRESSED(LEFT))        cam_vh += ALT(cam_turn_accel) * dt;
  if (PRESSED(DOWN))        cam_vv -= ALT(cam_turn_accel) * dt;
  if (PRESSED(UP))          cam_vv += ALT(cam_turn_accel) * dt;
  if (PRESSED(LEFT_BRACKET))  rotate_mesh(current_mesh, -rotate_vel * dt);
  if (PRESSED(RIGHT_BRACKET)) rotate_mesh(current_mesh, rotate_vel * dt);
  if (PRESSED(MINUS)) depth -= ALT(depth_vel) * dt, proj_update = 1;
  if (PRESSED(EQUAL)) depth += ALT(depth_vel) * dt, proj_update = 1;
#undef PRESSED
}

int main(int argc, const char **argv)
{
  for (int i = 1; i < argc; ++i) {
    const char *arg = argv[i];
    if (num_meshes < MAX_MESHES)
      filenames[num_meshes++] = arg;
  }

  if (!num_meshes)
    num_meshes = DEFAULT_NUM_MESHES;

  load_mesh(&cage, "cage.obj");

  for (int i = 0; i < num_meshes; ++i) {
    Mesh *mesh = &meshes[i];
    load_mesh(mesh, filenames[i]);
    normalize_mesh(mesh);
    float angle = 2 * PI * i / num_meshes;
    float c = cosf(angle);
    float s = sinf(angle);
    mesh->transform = (Mat4){
      c, 0, -s, 2.0f * s,
      0, 1, 0, 0,
      s, 0, c, -2.0f * c,
      0, 0, 0, 1
    };
    mesh->ambient = (Vec3){ 0.25f, 0.1f, 0.0f };
    mesh->diffuse = (Vec3){ 0.5f, 0.2f, 0.0f };
  }

  // ---- Initialize GLFW & OpenGL

  glfwInit();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHintString(GLFW_WAYLAND_APP_ID, "model-viewer");

  GLFWwindow *window = glfwCreateWindow(800, 600, "Model Viewer", NULL, NULL);

  if (!window) {
    printf("Failed to create GLFW window\n");
    return -1;
  }

  glfwMakeContextCurrent(window);
  glfwSetFramebufferSizeCallback(window, resize_callback);
  glfwSetKeyCallback(window, key_callback);

  glewInit();

  GLuint program = compile_program("shader.glsl");

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);

  // this is required before updating uniforms
  glUseProgram(program);

  proj_location = glGetUniformLocation(program, "proj");
  camera_location = glGetUniformLocation(program, "camera");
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
  intensity_location = glGetUniformLocation(program, "intensity");

  prepare_mesh(&cage);
  for (int i = 0; i < num_meshes; ++i)
    prepare_mesh(&meshes[i]);

  glUniform3f(light_location, 0.0f, 1.5f, 0.0f);
  glUniform3f(specular_location, 1.0f, 1.0f, 1.0f);
  glUniform1f(intensity_location, 10.0f);

  // ---- Generate Texture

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

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

  // ---- Main Loop

  float prev_time = glfwGetTime();

  while (!glfwWindowShouldClose(window))
  {
    float current_time = glfwGetTime();
    float dt = current_time - prev_time;
    prev_time = current_time;

    process_input(window, dt);

    if (proj_update) {
      int width, height;
      glfwGetFramebufferSize(window, &width, &height);
      float proj[] = {
        depth * height / width, 0, 0, 0,
        0, depth, 0, 0,
        0, 0, (far + near) / (near - far), 2.0f * far * near / (far - near),
        0, 0, -1, 0
      };
      glUniformMatrix4fv(proj_location, 1, GL_TRUE, proj);
      glViewport(0, 0, width, height);
      proj_update = 0;
    }

    cam_x += (cam_vx -= cam_vx * cam_move_drag * dt) * dt;
    cam_y += (cam_vy -= cam_vy * cam_move_drag * dt) * dt;
    cam_z += (cam_vz -= cam_vz * cam_move_drag * dt) * dt;
    cam_h += (cam_vh -= cam_vh * cam_turn_drag * dt) * dt;
    cam_v += (cam_vv -= cam_vv * cam_turn_drag * dt) * dt;

#define CLAMP(x, v, min, max) \
    if (x < min) x = min, v = 0; \
    else if (x > max) x = max, v = 0
    CLAMP(cam_x, cam_vx, -4.9f, 4.9f);
    CLAMP(cam_y, cam_vy, 0.1f, 9.9f);
    CLAMP(cam_z, cam_vz, -4.9f, 4.9f);
    CLAMP(cam_v, cam_vv, -0.5f * PI, 0.5f * PI);
#undef CLAMP

    float ch = cosf(cam_h);
    float sh = sinf(cam_h);
    float cv = cosf(cam_v);
    float sv = sinf(cam_v);
    float svsh = sv * sh;
    float svch = sv * ch;
    float cvsh = cv * sh;
    float cvch = cv * ch;
    float camera[] = {
      ch, 0, -sh, -(ch * cam_x - sh * cam_z),
      svsh, cv, svch, -(svsh * cam_x + cv * cam_y + svch * cam_z),
      cvsh, -sv, cvch, -(cvsh * cam_x - sv * cam_y + cvch * cam_z),
      0, 0, 0, 1
    };
    glUniformMatrix4fv(camera_location, 1, GL_TRUE, camera);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    render_mesh(&cage);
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
