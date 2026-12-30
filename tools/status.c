/*
 * status.c - write the current cprime status image as SVG.
 *
 * Update the measures below from the gate reports, then regenerate status.svg:
 *
 *   build\cprime.exe -o build\status.exe tools\status.c
 *   build\status.exe
 */

#include <stdio.h>
#include <stdarg.h>

#define CENSUS_COMPILE         1641u
#define CENSUS_LINK            1552u
#define CENSUS_TOTAL           2183u
#define SELF_CPC_US            2141845u
#define SELF_CLANG_US          1103027u
#define SOURCE_LINES           49353u
#define SELF_BUILT_BYTES       3371008u
#define BUNDLED_BYTES          1144832u

#define WIDTH                  900
#define HEIGHT                 594

static void emit(FILE* out, const char* format, ...) {
  char line[2048];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  fputs(line, out);
}

static unsigned permille(unsigned value, unsigned total) {
  return total ? (value * 1000u + total / 2u) / total : 0u;
}

static void format_uint(char* out, unsigned value) {
  if (value >= 1000u) sprintf(out, "%u,%03u", value / 1000u, value % 1000u);
  else sprintf(out, "%u", value);
}

static void format_mb(char* out, unsigned bytes) {
  unsigned hundredths = (bytes + 5000u) / 10000u;
  sprintf(out, "%u.%02u MB", hundredths / 100u, hundredths % 100u);
}

static void rect(FILE* out, int x, int y, int w, int h, int radius,
                 const char* fill) {
  emit(out, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" "
            "fill=\"%s\"/>\n",
       x, y, w, h, radius, fill);
}

static void panel(FILE* out, int x, int y, int w, int h) {
  emit(out, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"16\" "
            "fill=\"#1e293b\" stroke=\"#475569\" stroke-width=\"2\"/>\n",
       x, y, w, h);
}

static void text(FILE* out, int x, int y, int size, const char* fill,
                 const char* weight, const char* anchor, const char* value) {
  emit(out, "<text x=\"%d\" y=\"%d\" font-size=\"%d\" fill=\"%s\" "
            "font-weight=\"%s\" text-anchor=\"%s\">%s</text>\n",
       x, y, size, fill, weight, anchor, value);
}

static void coverage_metric(FILE* out, int x, const char* percent,
                            const char* count) {
  text(out, x, 166, 38, "#60a5fa", "700", "start", percent);
  text(out, x, 192, 20, "#cbd5e1", "500", "start", count);
}

static void size_metric(FILE* out, int x, const char* value,
                        const char* name, const char* detail) {
  text(out, x, 302, 38, "#f8fafc", "700", "start", value);
  text(out, x, 332, 20, "#f8fafc", "600", "start", name);
  text(out, x, 356, 20, "#cbd5e1", "500", "start", detail);
}

static void speed_row(FILE* out, int y, const char* name, const char* time,
                      int width, const char* color) {
  rect(out, 300, y - 18, 420, 20, 10, "#334155");
  rect(out, 300, y - 18, width, 20, 10, color);
  text(out, 52, y, 20, "#f8fafc", "600", "start", name);
  text(out, 848, y + 1, 24, "#f8fafc", "700", "end", time);
}

int main(void) {
  FILE* out;
  char compile_rate[32], link_rate[32], faster[32];
  char cpc_time[32], clang_time[32];
  char source_lines[32], self_size[32], bundled_size[32];
  char compile_count[64], link_count[64], speed_detail[160];
  unsigned compile_permille = permille(CENSUS_COMPILE, CENSUS_TOTAL);
  unsigned link_permille = permille(CENSUS_LINK, CENSUS_TOTAL);
  unsigned faster_permille = permille(SELF_CPC_US - SELF_CLANG_US, SELF_CPC_US);
  unsigned cpc_ms = (SELF_CPC_US + 500u) / 1000u;
  unsigned clang_ms = (SELF_CLANG_US + 500u) / 1000u;
  int cpc_width = 420;
  int clang_width = (int)((SELF_CLANG_US * (unsigned)cpc_width) / SELF_CPC_US);

  out = fopen("status.svg", "wb");
  if (!out) return 1;

  sprintf(compile_rate, "%u.%u%%", compile_permille / 10u, compile_permille % 10u);
  sprintf(link_rate, "%u.%u%%", link_permille / 10u, link_permille % 10u);
  sprintf(faster, "%u.%u%% faster", faster_permille / 10u, faster_permille % 10u);
  sprintf(cpc_time, "%u.%03u s", cpc_ms / 1000u, cpc_ms % 1000u);
  sprintf(clang_time, "%u.%03u s", clang_ms / 1000u, clang_ms % 1000u);
  format_uint(source_lines, SOURCE_LINES);
  format_mb(self_size, SELF_BUILT_BYTES);
  format_mb(bundled_size, BUNDLED_BYTES);
  sprintf(compile_count, "%u / %u compile", CENSUS_COMPILE, CENSUS_TOTAL);
  sprintf(link_count, "%u / %u link", CENSUS_LINK, CENSUS_TOTAL);
  sprintf(speed_detail,
          "Clang-built cpc.exe is %s. Objects are byte-identical.", faster);

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
  fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"900\" "
        "height=\"594\" viewBox=\"0 0 900 594\" role=\"img\" "
        "aria-label=\"cprime compiler status\">\n", out);
  fputs("<style>text{font-family:'Segoe UI',Arial,sans-serif}</style>\n", out);
  rect(out, 0, 0, WIDTH, HEIGHT, 0, "#0b1220");

  text(out, 30, 58, 46, "#f8fafc", "700", "start", "cprime");
  text(out, 186, 54, 22, "#cbd5e1", "500", "start",
       "C and C++17 compiler for Windows x64");

  panel(out, 30, 82, 840, 122);
  text(out, 52, 114, 20, "#94a3b8", "700", "start", "C++17 COVERAGE");
  text(out, 848, 114, 20, "#fbbf24", "700", "end", "IN PROGRESS");
  coverage_metric(out, 52, compile_rate, compile_count);
  coverage_metric(out, 460, link_rate, link_count);

  panel(out, 30, 220, 840, 154);
  text(out, 52, 250, 20, "#94a3b8", "700", "start", "SIZE");
  size_metric(out, 52, source_lines, "source lines", "src/**");
  size_metric(out, 322, bundled_size, "bundled cpc.exe", "ready to use");
  size_metric(out, 592, self_size, "self-built cprime", "from src/cprime.c");

  panel(out, 30, 390, 840, 176);
  text(out, 52, 422, 20, "#94a3b8", "700", "start",
       "SELF-COMPILE SPEED (MEDIAN)");
  speed_row(out, 467, "self-built cprime", cpc_time, cpc_width, "#38bdf8");
  speed_row(out, 510, "Clang-built cpc.exe", clang_time, clang_width, "#2dd4bf");
  text(out, 52, 552, 22, "#5eead4", "600", "start", speed_detail);

  fputs("</svg>\n", out);
  if (fclose(out) != 0) return 1;
  return 0;
}
