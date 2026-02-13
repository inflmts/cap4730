#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <png.h>

#define PI 3.14159265358979323846

typedef struct {
  float x, y, z, dx, dy, dz;
} Ray;

typedef struct {
  unsigned char r, g, b;
} Color;

typedef struct {
  float x, y, z;
  float intensity;
} Light;

typedef struct {
  float kd, ks;
  Color color;
  float km;
} Material;

typedef struct {
  float x, y, z, r;
  Material mat;
} Sphere;

typedef struct {
  float x1, y1, z1, x2, y2, z2, x3, y3, z3;
  Material mat;
} Triangle;

static int scr_width = 384;
static int scr_height = 256;
static int orthographic = 0;
static int no_shade = 0;
static int init_limit = 2;
static int animate = 0;

static float cam_x, cam_y, cam_z;
static float cam_dx, cam_dy, cam_dz;
static float cam_ux, cam_uy, cam_uz;
static float cam_vx, cam_vy, cam_vz;

#define NUM_LIGHTS sizeof(lights) / sizeof(Light)
#define NUM_SPHERES sizeof(spheres) / sizeof(Sphere)

//--------------------------------------
// SCENE

#define SKY_BLUE { 135, 206, 235 }

#define AMBIENT_LIGHT 0.25

#define NUM_FRAMES 125

static const Light lights[] = {
  { -4, 10, 0, 60 },
};

static const Sphere spheres[] = {
  { -1, .75, 0, .75, { 1, 1, { 0, 255, 0 } } },
  { 0, 3, -1, 1.25, { 1, 1, { 255, 0, 0 }, .km = .5 } },
  { 2, 1.25, -1, 1.25, { 1, 1, { 170, 0, 255 } } },
  { 1, .5, .5, .5, { 1, 1, { 0, 85, 255 } } },
};

static const Material floors[] = {
  { 1, .4, { 64, 64, 80 }, .km = .5 },
  { 1, .4, { 80, 80, 100 }, .km = .5 },
};

static float cam_tx = .5;
static float cam_ty = 1.5;
static float cam_tz = -1;
static float cam_dist = 25;
static float cam_ah = -20;
static float cam_av = 20;
static float cam_width = 10;
static float cam_depth = 20;

//--------------------------------------
// PERSPECTIVE CAMERA
//
// The camera is scaled so that the width of the screen (scr_width) is
// cam_width world units at the view plane, which is positioned cam_depth units
// in front of the camera.
//
// u is in the range [0, scr_width - 1].
// We adjust the range to [-scr_width/2 + 0.5, scr_width/2 - 0.5],
// then multiply by cam_scale to get the distance along the u vector.
// v is handled similarly.
//

static void generate_ray_perspective(int u, int v, Ray *out)
{
  float cam_scale = cam_width / scr_width;
  float fu = ((u + 0.5f) - 0.5f * scr_width) * cam_scale;
  float fv = -((v + 0.5f) - 0.5f * scr_height) * cam_scale;
  float len = sqrt(cam_depth * cam_depth + fu * fu + fv * fv);

  out->x = cam_x;
  out->y = cam_y;
  out->z = cam_z;
  out->dx = (cam_dx * cam_depth + cam_ux * fu + cam_vx * fv) / len;
  out->dy = (cam_dy * cam_depth + cam_uy * fu + cam_vy * fv) / len;
  out->dz = (cam_dz * cam_depth + cam_uz * fu + cam_vz * fv) / len;
}

//--------------------------------------
// ORTHOGRAPHIC CAMERA

static void generate_ray_orthographic(int u, int v, Ray *out)
{
  float cam_scale = cam_width / scr_width;
  float fu = ((u + 0.5f) - 0.5f * scr_width) * cam_scale;
  float fv = -((v + 0.5f) - 0.5f * scr_height) * cam_scale;

  out->x = cam_x + cam_ux * fu + cam_vx * fv;
  out->y = cam_y + cam_uy * fu + cam_vy * fv;
  out->z = cam_z + cam_uz * fu + cam_vz * fv;
  out->dx = cam_dx;
  out->dy = cam_dy;
  out->dz = cam_dz;
}

static void update_camera(void)
{
  float ah = cam_ah * PI / 180.0f;
  float av = cam_av * PI / 180.0f;
  float cos_ah = cos(ah);
  float sin_ah = sin(ah);
  float cos_av = cos(av);
  float sin_av = sin(av);

  cam_dx = sin_ah * cos_av;
  cam_dy = -sin_av;
  cam_dz = -cos_ah * cos_av;

  cam_x = cam_tx - cam_dist * cam_dx;
  cam_y = cam_ty - cam_dist * cam_dy;
  cam_z = cam_tz - cam_dist * cam_dz;

  cam_ux = cos_ah;
  cam_uz = sin_ah;

  cam_vx = cam_uy * cam_dz - cam_uz * cam_dy;
  cam_vy = cam_uz * cam_dx - cam_ux * cam_dz;
  cam_vz = cam_ux * cam_dy - cam_uy * cam_dx;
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

  return 0;
}

static void raycast(float x, float y, float z, float dx, float dy, float dz, unsigned char *out, int limit)
{
  const void *closest = NULL;
  float closest_t = HUGE_VALF;
  float nx, ny, nz;
  const Material *mat = NULL;

  //--------------------------------------
  // RAY-SPHERE INTERSECTION
  //
  // We translate the coordinate system so that the sphere is centered at the
  // origin. Let p be the origin of the ray, d be the direction of the ray, and
  // r be the radius of the sphere.
  //
  // The equation of the ray is:
  //
  //    p + dt      for t > 0
  //
  // The equation of the sphere is:
  //
  //    x^2 - r^2 = 0
  //
  // Substituting the ray into the sphere equation yields:
  //
  //    (p + dt)^2 - r^2 = 0
  //
  // Solving for t:
  //
  //        -pd ± sqrt((pd)^2 - (dd)(pp - r^2))
  //    t = -----------------------------------
  //                        dd
  //
  // Since d is a unit vector, dd = 1. Thus:
  //
  //    t = -pd ± sqrt((pd)^2 - pp + r^2)
  //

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

    if (t > 0 && t < closest_t) {
      closest = sphere;
      closest_t = t;
      nx = (px + t * dx) / sphere->r;
      ny = (py + t * dy) / sphere->r;
      nz = (pz + t * dz) / sphere->r;
      mat = &sphere->mat;
    }
  }

  // intersect with floor

  float floor_t;

  if (y > 0.0f && dy < 0.0f && (floor_t = -y / dy) < closest_t) {
    float ix = x + floor_t * dx;
    float iz = z + floor_t * dz;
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

  // no intersection, use background color (black)
  if (!closest) {
    out[0] = out[1] = out[2] = 0;
    return;
  }

  // calculate shading

  if (no_shade) {
    out[0] = mat->color.r;
    out[1] = mat->color.g;
    out[2] = mat->color.b;
    return;
  }

  float ld = AMBIENT_LIGHT;
  float ls = 0.0f;

  float ix = x + closest_t * dx;
  float iy = y + closest_t * dy;
  float iz = z + closest_t * dz;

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

    // process shadows
    if (intersect_scene(ix, iy, iz, lx, ly, lz, ldist, closest))
      continue;

    // diffuse = kd * intensity * max(0, n * l)

    float nl = nx * lx + ny * ly + nz * lz;

    if (nl > 0)
      ld += mat->kd * light->intensity * nl / ll;

    // r = 2(n * l)n - l
    // specular = ks * max(0, -d * r) ^ se

    // We cannot use the Blinn-Phong approximation because neither the light
    // vector nor the camera vector are constant, due to the use of a point
    // light and a perspective camera, respectively.

    float rx = 2.0f * nl * nx - lx;
    float ry = 2.0f * nl * ny - ly;
    float rz = 2.0f * nl * nz - lz;

    float dr = -(dx * rx + dy * ry + dz * rz);

    if (dr > 0) {
      dr *= dr;
      dr *= dr;
      dr *= dr;
      dr *= dr;
      ls += mat->ks * light->intensity * dr / ll;
    }
  }

  ls *= 255.0f;

  float r = ld * mat->color.r + ls;
  float g = ld * mat->color.g + ls;
  float b = ld * mat->color.b + ls;

  if (limit && mat->km) {
    // reflection = 2(n * -d)n + d
    //            = d - 2(n * d)n

    float nd = nx * dx + ny * dy + nz * dz;
    float rx = dx - 2.0f * nd * nx;
    float ry = dy - 2.0f * nd * ny;
    float rz = dz - 2.0f * nd * nz;
    unsigned char rec[3];

    raycast(ix, iy, iz, rx, ry, rz, rec, limit - 1);

    r += rec[0] * mat->km;
    g += rec[1] * mat->km;
    b += rec[2] * mat->km;
  }

  out[0] = r < 255.0f ? r : 255;
  out[1] = g < 255.0f ? g : 255;
  out[2] = b < 255.0f ? b : 255;
}

static void render(unsigned char *image)
{
  unsigned char *pixel = image;
  Ray ray;

  for (int v = 0; v < scr_height; v++) {
    for (int u = 0; u < scr_width; u++) {
      if (orthographic)
        generate_ray_orthographic(u, v, &ray);
      else
        generate_ray_perspective(u, v, &ray);

      raycast(ray.x, ray.y, ray.z, ray.dx, ray.dy, ray.dz, pixel, init_limit);

      pixel += 3;
    }
  }
}

//--------------------------------------
// EXPORT

// Write the image to an uncompressed BMP file.
// The file should be opened for writing in binary mode.
// Note: The file will be *much larger* than the equivalent PNG file.
// The only reason this format is supported is in case the TAs can't install
// libpng for whatever reason.

// https://en.wikipedia.org/wiki/BMP_file_format

static int write_bmp(FILE *file, const unsigned char *data)
{
  uint32_t data_size = 3 * scr_width * scr_height;
  uint32_t file_size = 54 + data_size;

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

  //static unsigned char padding[4];
  //int pad = 3 - ~row_stride & 3;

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
  }

  return 0;
}

// Write the image as a PNG file.
// The file should be opened for writing in binary mode.

static int write_png(FILE *file, const unsigned char *data)
{
  png_image image = {
    .opaque = NULL,
    .version = PNG_IMAGE_VERSION,
    .width = scr_width,
    .height = scr_height,
    .format = PNG_FORMAT_RGB
  };

  png_image_write_to_stdio(&image, file, 0, data, 0, NULL);

  png_image_free(&image);

  return 0;
}

#define FORMAT_AUTO 0
#define FORMAT_BMP 1
#define FORMAT_PNG 2
#define FORMAT_DEFAULT FORMAT_PNG

int detect_format(const char *filename)
{
  const char *s, *ext = NULL;

  for (s = filename; *s; ++s)
    if (*s == '.')
      ext = s + 1;

  if (!ext)
    return FORMAT_DEFAULT;

  if (!strcmp(ext, "bmp"))
    return FORMAT_BMP;

  if (!strcmp(ext, "png"))
    return FORMAT_PNG;

  return FORMAT_DEFAULT;
}

static const char *const help =
  "Usage: rt [options] [file]\n"
  "Options:\n"
  "  -orth        use orthographic camera\n"
  "  -noshade     disable shaders\n"
  "  -norecurse   disable mirror effects\n"
  "  -bmp, -png   select output format\n"
  "  -help        show this help message\n"
;

int main(int argc, char **argv)
{
  // parse command line arguments

  int format = FORMAT_AUTO;
  const char *filename = "test.png";

  for (int i = 1; i < argc; ++i) {
    const char *arg = argv[i];
    if (!strcmp(arg, "-h") || !strcmp(arg, "-help") || !strcmp(arg, "--help")) {
      fputs(help, stdout);
      return 0;
    } else if (!strcmp(arg, "-orth")) {
      orthographic = 1;
    } else if (!strcmp(arg, "-noshade")) {
      no_shade = 1;
    } else if (!strcmp(arg, "-norecurse")) {
      init_limit = 0;
    } else if (!strcmp(arg, "-animate")) {
      animate = 1;
    } else if (!strcmp(arg, "-bmp")) {
      format = FORMAT_BMP;
    } else if (!strcmp(arg, "-png")) {
      format = FORMAT_PNG;
    } else if (*arg != '-') {
      filename = arg;
    } else {
      fprintf(stderr, "Invalid option: %s\n", arg);
      return 2;
    }
  }

  if (format == FORMAT_AUTO)
    format = detect_format(filename);

  unsigned char *image = malloc(3 * scr_width * scr_height);

  if (!image) {
    fprintf(stderr, "Failed to allocate image.\n");
    return 1;
  }

  if (animate) {
    for (int i = 0; i < NUM_FRAMES; ++i) {
      float osc = cos(2.0f * PI * i / NUM_FRAMES);
      cam_ah = 360.0f * i / NUM_FRAMES;
      cam_av = 15.0f + 10.0f * osc;
      update_camera();
      render(image);
      fwrite(image, 3 * scr_width * scr_height, 1, stdout);
    }
    return 0;
  }

  update_camera();

  render(image);

  // export image

  FILE *file = fopen(filename, "wb");

  if (!file) {
    fprintf(stderr, "Failed to open image file: %s\n", filename);
    return 1;
  }

  if (format == FORMAT_BMP) {
    write_bmp(file, image);
  } else if (format == FORMAT_PNG) {
    write_png(file, image);
  }

  fclose(file);

  free(image);
}
