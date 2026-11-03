#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"

/* Only the platform and FreeType calls are stubbed. The runner inserts the
 * production font implementation below, including UTF-8 decoding and pixels. */
typedef enum { PlSharedFontType_Standard = 0, PlSharedFontType_KO = 4 } PlSharedFontType;
typedef struct { void *address; unsigned size; } PlFontData;
#define R_FAILED(result) ((result) != 0)
#define FT_LOAD_RENDER 4
typedef struct { int tag; } *FT_Library;
typedef struct {
  unsigned width, rows;
  int pitch;
  unsigned char *buffer;
} TestBitmap;
typedef struct {
  TestBitmap bitmap;
  int bitmap_left, bitmap_top;
  struct { long x; } advance;
} *FT_GlyphSlot;
typedef struct { struct { long ascender; } metrics; } *TestSize;
typedef struct {
  int type;
  FT_GlyphSlot glyph;
  TestSize size;
} *FT_Face;

Config config;
static int checks, requests, last_type, init_calls, new_faces, done_faces, done_libraries;
static int fail_font = -1, fail_face = -1, fail_init;
static unsigned char standard_data, korean_data = 4, coverage = 255;
static int drawn_type;
static uint32_t codepoints[8];
static int codepoint_count;
#define CHECK(condition) do { checks++; if (!(condition)) { \
  fprintf(stderr,"line %d: %s\n",__LINE__,#condition); return 1; \
} } while (0)

static int debugPrintf(char *text, ...) { (void)text; return 0; }
static int plGetSharedFontByType(PlFontData *font, PlSharedFontType type) {
  requests++; last_type = type;
  if ((int)type == fail_font) return 1;
  font->address = type == PlSharedFontType_KO ? &korean_data : &standard_data;
  font->size = 1;
  return 0;
}
static int FT_Init_FreeType(FT_Library *library) {
  init_calls++;
  if (fail_init) return 1;
  *library = calloc(1,sizeof **library);
  return *library == NULL;
}
static int FT_New_Memory_Face(FT_Library library, const unsigned char *data,
                              long size, long index, FT_Face *out) {
  (void)library; (void)size; (void)index;
  if (*data == fail_face) return 1;
  FT_Face face = calloc(1,sizeof *face);
  if (!face) exit(2);
  face->type = *data;
  face->glyph = calloc(1,sizeof *face->glyph);
  face->size = calloc(1,sizeof *face->size);
  if (!face->glyph || !face->size) exit(2);
  face->size->metrics.ascender = 8L << 6;
  face->glyph->bitmap.buffer = &coverage;
  face->glyph->bitmap_top = 1;
  *out = face; new_faces++;
  return 0;
}
static int FT_Done_Face(FT_Face face) {
  done_faces++;
  free(face->glyph); free(face->size); free(face);
  return 0;
}
static int FT_Done_FreeType(FT_Library library) {
  done_libraries++; free(library); return 0;
}
static int FT_Set_Pixel_Sizes(FT_Face face, unsigned width, unsigned height) {
  (void)face; (void)width; (void)height; return 0;
}
static int FT_Load_Char(FT_Face face, unsigned long cp, int flags) {
  (void)flags;
  drawn_type = face->type;
  if (codepoint_count < 8) codepoints[codepoint_count++] = (uint32_t)cp;
  face->glyph->advance.x = 1L << 6;
  face->glyph->bitmap.width = face->type == 4 || cp < 128 ? 1 : 0;
  face->glyph->bitmap.rows = 1;
  face->glyph->bitmap.pitch = 1;
  return 0;
}

/* PRODUCTION_FONT_CODE */

static int draw(const char *text) {
  int count = 0;
  int *pixels = gfx_draw_font(text,16,32,16,&count);
  if (!pixels || count != 513) { free(pixels); return 0; }
  int width = pixels[0]; free(pixels); return width;
}

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  const char *scenario = argv[1];
  if (!strcmp(scenario,"selection")) {
    for (int language=0; language<12; language++) {
      config.language=language; gfx_init();
      CHECK(last_type == (language == 10 ? 4 : 0));
      int before=requests;
      CHECK(draw("A") == 1);
      CHECK(requests == before);
      CHECK(drawn_type == (language == 10 ? 4 : 0));
    }
    CHECK(init_calls == 1);
    CHECK(new_faces == 3 && done_faces == 2);
  } else if (!strcmp(scenario,"switch")) {
    config.language=LANG_EN; gfx_init();
    CHECK(draw("A") == 1 && drawn_type == 0);
    config.language=LANG_KO; codepoint_count=0;
    int count=0;
    int *pixels=gfx_draw_font("\xed\x95\x9c\xea\xb8\x80",16,32,16,&count);
    CHECK(pixels && pixels[0] == 2 && count == 513);
    CHECK(codepoint_count == 2 && codepoints[0] == 0xd55c && codepoints[1] == 0xae00);
    CHECK(drawn_type == 4);
    CHECK((uint32_t)pixels[1+7*32] == 0xffffffffu);
    CHECK((uint32_t)pixels[2+7*32] == 0xffffffffu);
    free(pixels);
    int before=requests;
    CHECK(draw("A") == 1 && requests == before);
    config.language=LANG_EN;
    CHECK(draw("ABC") == 3 && drawn_type == 0);
    CHECK(init_calls == 1 && new_faces == 3 && done_faces == 2);
  } else if (!strcmp(scenario,"service-failure") || !strcmp(scenario,"replacement-failure")) {
    config.language=LANG_EN; gfx_init();
    CHECK(draw("A") == 1);
    config.language=LANG_KO;
    if (!strcmp(scenario,"service-failure")) fail_font=4; else fail_face=4;
    CHECK(draw("A") == 1 && drawn_type == 0);
    CHECK(new_faces == 1 && done_faces == 0 && done_libraries == 0);
    int before=requests;
    for (int i=0;i<8;i++) CHECK(draw("A") == 1);
    CHECK(requests == before);
    config.language=LANG_EN; CHECK(draw("A") == 1);
    fail_font=fail_face=-1;
    config.language=LANG_KO;
    CHECK(draw("A") == 1 && drawn_type == 4);
  } else if (!strcmp(scenario,"init-failure") || !strcmp(scenario,"face-failure")) {
    config.language=LANG_KO;
    if (!strcmp(scenario,"init-failure")) fail_init=1; else fail_face=4;
    gfx_init();
    CHECK(draw("A") == 0 && new_faces == 0);
    CHECK(requests == 1 && init_calls == 1);
    CHECK(done_libraries == (!strcmp(scenario,"face-failure") ? 1 : 0));
    fail_init=0; fail_face=-1;
    config.language=LANG_EN;
    CHECK(draw("A") == 1 && drawn_type == 0);
    CHECK(init_calls == 2 && new_faces == 1);
  } else return 2;
  printf("PASS: %s (%d checks)\n",scenario,checks);
  return 0;
}
