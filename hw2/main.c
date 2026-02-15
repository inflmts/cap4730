#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

#define PI 3.14159265358979323846

typedef struct {
  float r, g, b;
} Color;

typedef struct {
  float x, y, z;
  float intensity;
} Light;

typedef struct {
  Color color;
  float ks, km;
} Material;

typedef struct {
  float x, y, z, r;
  Material mat;
} Sphere;

typedef struct {
  float x1, y1, z1, x2, y2, z2, x3, y3, z3, x4, y4, z4;
  float ex1, ey1, ez1, ex2, ey2, ez2, ex3, ey3, ez3, ex4, ey4, ez4;
  float nx, ny, nz;
  Material mat;
} Quad;

static int orthographic = 0;
static int no_shade = 0;
static int no_shadows = 0;
static int recurse_limit = 2;
static int animate = 0;

static float cam_x, cam_y, cam_z;
static float cam_dx, cam_dy, cam_dz;
static float cam_ux, cam_uy, cam_uz;
static float cam_vx, cam_vy, cam_vz;
static float cam_scale;

#define NUM_LIGHTS (sizeof(lights) / sizeof(Light))
#define NUM_SPHERES (sizeof(spheres) / sizeof(Sphere))
#define NUM_QUADS (sizeof(quads) / sizeof(Quad))

//--------------------------------------
// SCENE

#define BG_COLOR { 0, 0, 0 }
#define SKY_BLUE { 135, 206, 235 }

#define LOGO_MATERIAL { { 255, 255, 255 }, 2, .2 }

static Light lights[] = {
  { -3, 3, 6, 30 },
  { -2, 7, -2, 40 },
  //{ 0, .25, .25, 10 },
};

static Sphere spheres[] = {
  { -2, .75, .25, .75, { { 0, 170, 0 }, 1, .2 } },
  { -2.75, 1, -1.75, 1, { { 255, 170, 0 }, 1, .2 } },
  { -1.75, 3, -3, 1.25, { { 255, 0, 0 }, 1, .2 } },
  { 2, 1.25, -3, 1.25, { { 170, 0, 255 }, .5, .2 } },
  { 1.5, .5, -1.25, .5, { { 0, 85, 255 }, 1, .2 } },
};

#define QUAD(x1, y1, z1, x2, y2, z2, x3, y3, z3, x4, y4, z4, nx, ny, nz, mat) \
  { (x1), (y1), (z1), (x2), (y2), (z2), (x3), (y3), (z3), (x4), (y4), (z4), \
    (x2) - (x1), (y2) - (y1), (z2) - (z1), \
    (x3) - (x2), (y3) - (y2), (z3) - (z2), \
    (x4) - (x3), (y4) - (y3), (z4) - (z3), \
    (x1) - (x4), (y1) - (y4), (z1) - (z4), \
    (nx), (ny), (nz), mat }

#define LOGO(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) \
  LOGO2(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p), \
  LOGO2(-(a), -(b), -(c), -(d), -(e), -(f), -(g), -(h), -(i), -(j), -(k), -(l), -(m), -(n), -(o), -(p))

#define LOGO2(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) \
  LOGO3(a, (b) + 2, c, (d) + 2, e, (f) + 2, g, (h) + 2, i, j, k, l, m, n, o, p)

#define LOGO3(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) \
  QUAD(a, b, 0, c, d, 0, e, f, 0, g, h, 0, 0, 0, 1, LOGO_MATERIAL), \
  QUAD(g, h, -.5, e, f, -.5, c, d, -.5, a, b, -.5, 0, 0, -1, LOGO_MATERIAL), \
  QUAD(a, b, 0, a, b, -.5, c, d, -.5, c, d, 0, i, j, 0, LOGO_MATERIAL), \
  QUAD(c, d, 0, c, d, -.5, e, f, -.5, e, f, 0, k, l, 0, LOGO_MATERIAL), \
  QUAD(e, f, 0, e, f, -.5, g, h, -.5, g, h, 0, m, n, 0, LOGO_MATERIAL), \
  QUAD(g, h, 0, g, h, -.5, a, b, -.5, a, b, 0, o, p, 0, LOGO_MATERIAL) \

static Quad quads[] = {
  LOGO(-1, .528, -1.44, .352, -1.19862, .24855, -1, .328,
       -.371891, .928477, 0, 0, .371891, -.928477, 1, 0),
  LOGO(-1.44, .352, -1, -.748, -1, -.248, -1.19862, .24855,
       -.928477, -.371891, 1, 0, .928477, .371891, 0, 0),
  LOGO(-.1, 1.1, -.8, 1.1, -.8, .288, -.1, .568,
       0, 1, -1, 0, .371891, -.928477, 1, 0),
  LOGO(-.1, .368, -.8, .088, -.8, -1.248, -.1, -.968,
       -.371891, .928477, -1, 0, .371891, -.928477, 1, 0),
};

static Material floors[] = {
  { { 64, 64, 80 }, 1, .4 },
  { { 96, 96, 120 }, 1, .4 },
};

static float cam_tx = 0;
static float cam_ty = 1.5;
static float cam_tz = -.25;
static float cam_dist = 20;
static float cam_ah = -20;
static float cam_av = 20;
static float cam_height = 8;
static float cam_depth = 15;

static int scr_width = 256;
static int scr_height = 256;

static int num_frames = 50;
static int fps = 10;

static void update_camera(void)
{
  float ah = cam_ah * PI / 180.0f;
  float av = cam_av * PI / 180.0f;
  float cos_ah = cos(ah);
  float sin_ah = sin(ah);
  float cos_av = cos(av);
  float sin_av = sin(av);

  cam_dx = cos_av * sin_ah;
  cam_dy = -sin_av;
  cam_dz = -cos_av * cos(ah);

  cam_x = cam_tx - cam_dist * cam_dx;
  cam_y = cam_ty - cam_dist * cam_dy;
  cam_z = cam_tz - cam_dist * cam_dz;

  cam_ux = cos_ah;
  cam_uy = 0.0f;
  cam_uz = sin_ah;

  cam_vx = sin_av * sin(ah);
  cam_vy = cos_av;
  cam_vz = -sin_av * cos(ah);

  cam_scale = cam_height / scr_height;
}

// This function just performs the intersection and returns true if the ray
// intersects with *any* object in the scene. Its primary use is for shadows.
// `ignore` should be a pointer to an object to ignore (typically the object we
// want to cast the shadow onto), or NULL to intersect with all objects.

static int intersect_scene(float x, float y, float z, float dx, float dy, float dz, float max_t, const void *ignore)
{
  for (int i = 0; i < NUM_SPHERES; ++i) {
    const Sphere *sphere = &spheres[i];

    if (sphere == ignore)
      continue;

    float px = x - sphere->x;
    float py = y - sphere->y;
    float pz = z - sphere->z;
    float pd = px * dx + py * dy + pz * dz;
    float pp = px * px + py * py + pz * pz;
    float det = pd * pd - pp + sphere->r * sphere->r;

    if (det < 0)
      continue;

    float t = -pd + sqrt(det);

    if (t > 0 && t < max_t)
      return 1;
  }

  for (int i = 0; i < NUM_QUADS; ++i) {
    const Quad *quad = &quads[i];

    if (quad == ignore)
      continue;

    if ((dy * quad->ez1 - dz * quad->ey1) * (quad->x1 - x)
      + (dz * quad->ex1 - dx * quad->ez1) * (quad->y1 - y)
      + (dx * quad->ey1 - dy * quad->ex1) * (quad->z1 - z) > 0
     || (dy * quad->ez2 - dz * quad->ey2) * (quad->x2 - x)
      + (dz * quad->ex2 - dx * quad->ez2) * (quad->y2 - y)
      + (dx * quad->ey2 - dy * quad->ex2) * (quad->z2 - z) > 0
     || (dy * quad->ez3 - dz * quad->ey3) * (quad->x3 - x)
      + (dz * quad->ex3 - dx * quad->ez3) * (quad->y3 - y)
      + (dx * quad->ey3 - dy * quad->ex3) * (quad->z3 - z) > 0
     || (dy * quad->ez4 - dz * quad->ey4) * (quad->x4 - x)
      + (dz * quad->ex4 - dx * quad->ez4) * (quad->y4 - y)
      + (dx * quad->ey4 - dy * quad->ex4) * (quad->z4 - z) > 0)
      continue;

    float dn = dx * quad->nx + dy * quad->ny + dz * quad->nz;

    if (!dn)
      continue; // ray parallel to plane

    float t = ((quad->x1 - x) * quad->nx + (quad->y1 - y) * quad->ny + (quad->z1 - z) * quad->nz) / dn;

    if (t > 0 && t < max_t)
      return 1;
  }

  return 0;
}

static Color raycast(float x, float y, float z, float dx, float dy, float dz, int limit)
{
  const void *closest = NULL;
  float closest_t = HUGE_VALF;
  float ix, iy, iz, nx, ny, nz;
  const Material *mat = NULL;

  for (int i = 0; i < NUM_SPHERES; ++i) {
    const Sphere *sphere = &spheres[i];

    float px = x - sphere->x;
    float py = y - sphere->y;
    float pz = z - sphere->z;
    float pd = px * dx + py * dy + pz * dz;
    float pp = px * px + py * py + pz * pz;
    float det = pd * pd - pp + sphere->r * sphere->r;

    if (det < 0)
      continue; // no intersection

    float t = -pd - sqrt(det);

    if (t <= 0 || t >= closest_t)
      continue;

    closest = sphere;
    closest_t = t;
    ix = x + t * dx;
    iy = y + t * dy;
    iz = z + t * dz;
    nx = (ix - sphere->x) / sphere->r;
    ny = (iy - sphere->y) / sphere->r;
    nz = (iz - sphere->z) / sphere->r;
    mat = &sphere->mat;
  }

  for (int i = 0; i < NUM_QUADS; ++i) {
    const Quad *quad = &quads[i];

    if ((dy * quad->ez1 - dz * quad->ey1) * (quad->x1 - x)
      + (dz * quad->ex1 - dx * quad->ez1) * (quad->y1 - y)
      + (dx * quad->ey1 - dy * quad->ex1) * (quad->z1 - z) < 0
     || (dy * quad->ez2 - dz * quad->ey2) * (quad->x2 - x)
      + (dz * quad->ex2 - dx * quad->ez2) * (quad->y2 - y)
      + (dx * quad->ey2 - dy * quad->ex2) * (quad->z2 - z) < 0
     || (dy * quad->ez3 - dz * quad->ey3) * (quad->x3 - x)
      + (dz * quad->ex3 - dx * quad->ez3) * (quad->y3 - y)
      + (dx * quad->ey3 - dy * quad->ex3) * (quad->z3 - z) < 0
     || (dy * quad->ez4 - dz * quad->ey4) * (quad->x4 - x)
      + (dz * quad->ex4 - dx * quad->ez4) * (quad->y4 - y)
      + (dx * quad->ey4 - dy * quad->ex4) * (quad->z4 - z) < 0)
      continue;

    float dn = dx * quad->nx + dy * quad->ny + dz * quad->nz;

    if (!dn)
      continue; // ray parallel to plane

    float t = ((quad->x1 - x) * quad->nx + (quad->y1 - y) * quad->ny + (quad->z1 - z) * quad->nz) / dn;

    if (t <= 0 || t >= closest_t)
      continue;

    closest = quad;
    closest_t = t;
    ix = x + t * dx;
    iy = y + t * dy;
    iz = z + t * dz;
    nx = quad->nx;
    ny = quad->ny;
    nz = quad->nz;
    mat = &quad->mat;
  }

  float floor_t;

  if (y > 0.0f && dy < 0.0f && (floor_t = -y / dy) < closest_t) {
    ix = x + floor_t * dx;
    iy = 0;
    iz = z + floor_t * dz;

    float ix2 = ix * 0.5f;
    float iz2 = iz * 0.5f;
    float ox = ix2 - floorf(ix2);
    float oz = iz2 - floorf(iz2);

    closest = &floors[(ox < 0.5f) == (oz < 0.5f)];
    closest_t = floor_t;
    nx = 0;
    ny = 1;
    nz = 0;
    mat = closest;
  }

  if (!closest)
    return (Color)BG_COLOR;

  if (no_shade)
    return mat->color;

  float ld = 0.25f;
  float ls = 0.0f;

  for (int i = 0; i < NUM_LIGHTS; ++i) {
    const Light *light = &lights[i];

    float lx = light->x - ix;
    float ly = light->y - iy;
    float lz = light->z - iz;
    float ll = lx * lx + ly * ly + lz * lz;
    float ldist = sqrt(ll);

    lx /= ldist;
    ly /= ldist;
    lz /= ldist;

    if (!no_shadows && intersect_scene(ix, iy, iz, lx, ly, lz, ldist, closest))
      continue;

    float nl = nx * lx + ny * ly + nz * lz;

    if (nl <= 0)
      continue;

    if (light->intensity < ll)
      ld += light->intensity * nl / ll;
    else
      ld += nl;

    float rx = 2.0f * nl * nx - lx;
    float ry = 2.0f * nl * ny - ly;
    float rz = 2.0f * nl * nz - lz;

    float dr = -(dx * rx + dy * ry + dz * rz);

    if (dr <= 0)
      continue;

    dr *= dr;
    dr *= dr;
    dr *= dr;
    dr *= dr;
    dr *= dr;
    ls += dr;
  }

  float s = ls * 255;
  float r = ld * mat->color.r + s;
  float g = ld * mat->color.g + s;
  float b = ld * mat->color.b + s;

  if (limit) {
    float nd = nx * dx + ny * dy + nz * dz;
    float rx = dx - 2.0f * nd * nx;
    float ry = dy - 2.0f * nd * ny;
    float rz = dz - 2.0f * nd * nz;

    Color rec = raycast(ix, iy, iz, rx, ry, rz, limit - 1);

    r += rec.r * 0.4f;
    g += rec.g * 0.4f;
    b += rec.b * 0.4f;
  }

  return (Color){ r, g, b };
}

static void render_pixel(int i, int j, unsigned char *pixel)
{
  float u = ((i + 0.5f) - 0.5f * scr_width) * cam_scale;
  float v = -((j + 0.5f) - 0.5f * scr_height) * cam_scale;
  float x, y, z, dx, dy, dz;

  if (orthographic) {
    x = cam_x + cam_ux * u + cam_vx * v;
    y = cam_y + cam_uy * u + cam_vy * v;
    z = cam_z + cam_uz * u + cam_vz * v;
    dx = cam_dx;
    dy = cam_dy;
    dz = cam_dz;
  } else {
    float len = sqrt(cam_depth * cam_depth + u * u + v * v);
    x = cam_x;
    y = cam_y;
    z = cam_z;
    dx = (cam_dx * cam_depth + cam_ux * u + cam_vx * v) / len;
    dy = (cam_dy * cam_depth + cam_uy * u + cam_vy * v) / len;
    dz = (cam_dz * cam_depth + cam_uz * u + cam_vz * v) / len;
  }

  Color rec = raycast(x, y, z, dx, dy, dz, recurse_limit);

  pixel[0] = rec.r > 255 ? 255 : rec.r;
  pixel[1] = rec.g > 255 ? 255 : rec.g;
  pixel[2] = rec.b > 255 ? 255 : rec.b;
}

static void render(unsigned char *image)
{
  unsigned char *pixel = image;

  for (int j = 0; j < scr_height; j++) {
    for (int i = 0; i < scr_width; i++) {
      render_pixel(i, j, pixel);
      pixel += 3;
    }
  }
}

static void render_frame(int i, unsigned char *image)
{
  float osc = cos(2.0f * PI * i / num_frames);
  cam_ah = -360.0f * i / num_frames;
  cam_av = 10.0f - 10.0f * osc;

//osc = cos(PI * i / num_frames);
//osc *= osc;
//osc *= osc;
//osc *= osc;
//osc *= osc;
//osc *= osc;
//osc *= osc;
//osc *= osc;
//osc *= osc;
//lights[2].intensity = 2.0f + 98.0f * osc;

  update_camera();
  render(image);
}

//--------------------------------------
// EXPORT

// Write the image to an uncompressed BMP file.
// The file should be opened for writing in binary mode.
// Note: The file will be *much larger* than the equivalent PNG file.
//
//    https://en.wikipedia.org/wiki/BMP_file_format
//    https://en.wikipedia.org/wiki/BMP_file_format#Example_1
//

static int write_image(FILE *file, const unsigned char *data)
{
  int data_size = 3 * scr_width * scr_height;
  int file_size = 54 + data_size;

#define PACK(x) (x) & 0xff, (x) >> 8 & 0xff, (x) >> 16 & 0xff, (x) >> 24 & 0xff

  unsigned char header[54] = {
    'B', 'M',           // file signature
    PACK(file_size),    // size of file
    0, 0, 0, 0,         // unused
    54, 0, 0, 0,        // offset of pixel data
    40, 0, 0, 0,        // size of DIB header
    PACK(scr_width),    // image width
    PACK(scr_height),   // image height
    1, 0,               // number of color planes
    24, 0,              // bit depth
    0, 0, 0, 0,         // compression
    PACK(data_size),    // size of pixel data
    19, 11, 0, 0,       // horizontal pixels per meter (2835)
    19, 11, 0, 0,       // vertical ...
    0, 0, 0, 0,         // no palette
    0, 0, 0, 0          // all colors are important
  };

#undef PACK

  fwrite(header, sizeof(header), 1, file);

  const unsigned char *row = data + data_size;
  int row_stride = 3 * scr_width;

  static unsigned char padding[4];
  int pad = -row_stride & 3;

  // The image is written bottom to top, pixels are inverted (BGR),
  // and each row needs to be padded to a multiple of 4 bytes.

  while (row > data) {
    const unsigned char *pixel, *end;
    end = row;
    row -= row_stride;
    for (pixel = row; pixel < end; pixel += 3) {
      fputc(pixel[2], file);
      fputc(pixel[1], file);
      fputc(pixel[0], file);
    }
    if (pad) {
      fwrite(padding, pad, 1, file);
    }
  }

  return 0;
}

static const char *const help =
  "Usage: rt [options] [file]\n"
  "Options:\n"
  "  -orth        use orthographic camera\n"
  "  -noshade     disable shaders\n"
  "  -norecurse   disable mirror effects\n"
  "  -help        show this help message\n"
;

int main(int argc, char **argv)
{
  const char *filename = "test.bmp";

  for (int i = 1; i < argc; ++i) {
    const char *arg = argv[i];
    if (!strcmp(arg, "-h") || !strcmp(arg, "-help") || !strcmp(arg, "--help")) {
      fputs(help, stdout);
      return 0;
    } else if (!strcmp(arg, "-left")) {
      cam_ah = 80.0f;
      cam_av = 45.0f;
    } else if (!strcmp(arg, "-below")) {
      cam_ah = 0.0f;
      cam_av = 0.0f;
    } else if (!strcmp(arg, "-orth")) {
      orthographic = 1;
    } else if (!strcmp(arg, "-noshade")) {
      no_shade = 1;
    } else if (!strcmp(arg, "-noshadows")) {
      no_shadows = 1;
    } else if (!strcmp(arg, "-norecurse")) {
      recurse_limit = 0;
    } else if (!strcmp(arg, "-animate")) {
      animate = 1;
    } else if (!strcmp(arg, "-high")) {
      scr_width = 512;
      scr_height = 512;
      num_frames = 25;
    } else if (*arg != '-') {
      filename = arg;
    } else {
      fprintf(stderr, "Invalid option: %s\n", arg);
      return 2;
    }
  }

  unsigned char *image = malloc(3 * scr_width * scr_height);

  if (!image) {
    fprintf(stderr, "Failed to allocate image.\n");
    return 1;
  }

#ifndef _WIN32
  if (animate) {
    int pipefd[2];

    if (pipe(pipefd)) {
      perror("pipe");
      return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
      perror("fork");
      return 1;
    }

    char video_size[32];
    snprintf(video_size, sizeof(video_size), "%dx%d", scr_width, scr_height);

    char framerate[16];
    snprintf(framerate, sizeof(framerate), "%d", fps);

    if (pid == 0) {
      close(pipefd[1]);

      if (dup2(pipefd[0], 0) == -1) {
        perror("dup2");
        _exit(1);
      }

      close(pipefd[0]);

      execlp("ffmpeg", "ffmpeg", "-y", "-loglevel", "warning",
             "-f", "rawvideo", "-pixel_format", "rgb24",
             "-video_size", video_size, "-framerate", framerate,
             "-i", "-", filename, (char *)NULL);

      perror("execlp");
      _exit(127);
    }

    close(pipefd[0]);

    int is_tty = isatty(2);

    for (int i = 0; i < num_frames; ++i) {
      render_frame(i, image);
      if (write(pipefd[1], image, 3 * scr_width * scr_height) < 3 * scr_width * scr_height) {
        perror("write");
        return 1;
      }
      if (is_tty)
        fprintf(stderr, "\rRendering [%d/%d]...", i + 1, num_frames);
    }

    if (is_tty)
      fprintf(stderr, " done.\n");

    close(pipefd[1]);

    free(image);

    wait(NULL);

    return 0;
  }
#endif

  update_camera();

  render(image);

  FILE *file = fopen(filename, "wb");

  if (!file) {
    fprintf(stderr, "Failed to open image file: %s\n", filename);
    return 1;
  }

  write_image(file, image);

  fclose(file);

  free(image);
}
