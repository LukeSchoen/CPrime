/*
 * status.c - write the current cprime status image as SVG.
 *
 * Update the measures below from a reviewed serial run and the measured
 * build outputs, then regenerate status.svg:
 *
 *   build\cprime.exe -o build\status.exe tools\status.c
 *   build\status.exe
 */

#include <stdio.h>
#include <stdarg.h>

#define CENSUS_COMPILE         2159u
#define CENSUS_COMPILE_TOTAL   2161u
#define CENSUS_LINK            2100u
#define CENSUS_LINK_TOTAL      2102u
#define CENSUS_RUN             1902u
#define CENSUS_RUN_TOTAL       2102u
#define CENSUS_ROWS            2183u
#define CENSUS_CXX20           22u

#define BUNDLED_BYTES          1459712u
#define COMPILER_BYTES         6614016u
#define RUNNER_BYTES           10072064u
#define SOURCE_LINES           70305u
#define SOURCE_FILES           25u

#define BUILD_COMPILER_US      1232000u
#define BUILD_SELFHOST_US      4869000u
#define BUILD_RUNNER_US        105000u

#define WIDTH                  1000
#define HEIGHT                 646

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
  if (value >= 1000000u)
    sprintf(out, "%u,%03u,%03u", value / 1000000u,
            (value / 1000u) % 1000u, value % 1000u);
  else if (value >= 1000u)
    sprintf(out, "%u,%03u", value / 1000u, value % 1000u);
  else
    sprintf(out, "%u", value);
}

static void format_mb(char* out, unsigned bytes) {
  unsigned hundredths = (bytes + 5000u) / 10000u;
  sprintf(out, "%u.%02u MB", hundredths / 100u, hundredths % 100u);
}

static void format_centis(char* out, unsigned us) {
  unsigned hundredths = (us + 5000u) / 10000u;
  sprintf(out, "%u.%02u s", hundredths / 100u, hundredths % 100u);
}

static void rect(FILE* out, int x, int y, int w, int h, int radius,
                 const char* fill) {
  emit(out, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" "
            "fill=\"%s\"/>\n",
       x, y, w, h, radius, fill);
}

static void panel(FILE* out, int x, int y, int w, int h) {
  emit(out, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"14\" "
            "fill=\"#162033\" stroke=\"#334155\" stroke-width=\"2\"/>\n",
       x, y, w, h);
}

static void text(FILE* out, int x, int y, int size, const char* fill,
                 const char* weight, const char* anchor, const char* value) {
  emit(out, "<text x=\"%d\" y=\"%d\" font-size=\"%d\" fill=\"%s\" "
            "font-weight=\"%s\" text-anchor=\"%s\">%s</text>\n",
       x, y, size, fill, weight, anchor, value);
}

static void progress(FILE* out, int x, int y, int w, int h, unsigned value,
                     unsigned total, const char* color) {
  int fill = (int)(((unsigned)w * permille(value, total)) / 1000u);
  rect(out, x, y, w, h, h / 2, "#293548");
  if (fill > 0) rect(out, x, y, fill, h, h / 2, color);
}

static void coverage_row(FILE* out, int y, const char* name,
                         unsigned value, unsigned total) {
  char percent[32];
  char count[64];
  unsigned pm = permille(value, total);

  sprintf(percent, "%u.%u%%", pm / 10u, pm % 10u);
  sprintf(count, "%u / %u", value, total);
  text(out, 52, y, 16, "#cbd5e1", "500", "start", name);
  text(out, 800, y, 22, "#60a5fa", "700", "end", percent);
  text(out, 948, y, 16, "#f8fafc", "600", "end", count);
  progress(out, 52, y + 12, 896, 10, value, total, "#38bdf8");
}

static void metric(FILE* out, int x, int y, const char* value, const char* name,
                   const char* detail) {
  text(out, x, y, 34, "#f8fafc", "700", "start", value);
  text(out, x, y + 26, 17, "#f8fafc", "600", "start", name);
  text(out, x, y + 48, 14, "#94a3b8", "400", "start", detail);
}

static void time_row(FILE* out, int y, const char* name, unsigned us,
                     unsigned max_us, const char* value) {
  int w = max_us ? (int)((440u * us) / max_us) : 0;
  text(out, 52, y, 16, "#cbd5e1", "500", "start", name);
  rect(out, 360, y - 13, 440, 14, 7, "#293548");
  if (w > 0) rect(out, 360, y - 13, w, 14, 7, "#38bdf8");
  text(out, 948, y, 18, "#f8fafc", "700", "end", value);
}

int main(void) {
  FILE* out;
  char bundled[32], compiler[32], runner[32], lines[32];
  char bundled_bytes[24], compiler_bytes[24], runner_bytes[24];
  char lines_detail[48], note[96];
  char t_compiler[32], t_selfhost[32], t_runner[32];
  unsigned max_us = BUILD_SELFHOST_US;
  int done = (CENSUS_COMPILE >= CENSUS_COMPILE_TOTAL) &&
             (CENSUS_LINK >= CENSUS_LINK_TOTAL) &&
             (CENSUS_RUN >= CENSUS_RUN_TOTAL);

  out = fopen("status.svg", "wb");
  if (!out) return 1;

  format_mb(bundled, BUNDLED_BYTES);
  format_mb(compiler, COMPILER_BYTES);
  format_mb(runner, RUNNER_BYTES);
  format_uint(lines, SOURCE_LINES);
  format_uint(bundled_bytes, BUNDLED_BYTES);
  format_uint(compiler_bytes, COMPILER_BYTES);
  format_uint(runner_bytes, RUNNER_BYTES);
  format_centis(t_compiler, BUILD_COMPILER_US);
  format_centis(t_selfhost, BUILD_SELFHOST_US);
  format_centis(t_runner, BUILD_RUNNER_US);
  sprintf(note, "%u raw pass rows; %u C++20 coroutine rows classified separately",
          CENSUS_ROWS, CENSUS_CXX20);

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
  fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1000\" "
        "height=\"646\" viewBox=\"0 0 1000 646\" role=\"img\" "
        "aria-label=\"cprime compiler status\">\n", out);
  fputs("<style>text{font-family:'Segoe UI',Arial,sans-serif}</style>\n", out);
  rect(out, 0, 0, WIDTH, HEIGHT, 0, "#0b1220");

  text(out, 30, 58, 44, "#f8fafc", "700", "start", "cprime");
  text(out, 970, 54, 17, "#94a3b8", "700", "end", "BUILD STATUS");

  panel(out, 30, 80, 940, 186);
  text(out, 52, 112, 22, "#f8fafc", "700", "start",
       "C++17 compatibility");
  text(out, 948, 112, 16, done ? "#4ade80" : "#fbbf24", "700", "end",
       done ? "COMPLETE" : "IN PROGRESS");
  coverage_row(out, 143, "compile", CENSUS_COMPILE, CENSUS_COMPILE_TOTAL);
  coverage_row(out, 181, "link", CENSUS_LINK, CENSUS_LINK_TOTAL);
  coverage_row(out, 219, "run", CENSUS_RUN, CENSUS_RUN_TOTAL);
  text(out, 52, 252, 13, "#94a3b8", "400", "start", note);

  panel(out, 30, 286, 940, 156);
  text(out, 52, 318, 18, "#f8fafc", "700", "start", "Compiler size");
  {
    char detail[64];
    sprintf(detail, "%s bytes checked in", bundled_bytes);
    metric(out, 52, 368, bundled, "cpc.exe", detail);
    sprintf(detail, "%s bytes self-built", compiler_bytes);
    metric(out, 282, 368, compiler, "cprime.exe", detail);
    sprintf(detail, "%s bytes gate runner", runner_bytes);
    metric(out, 512, 368, runner, "run.exe", detail);
    sprintf(lines_detail, "%u source files", SOURCE_FILES);
    metric(out, 742, 368, lines, "source lines", lines_detail);
  }

  panel(out, 30, 462, 940, 150);
  text(out, 52, 494, 18, "#f8fafc", "700", "start",
       "Build time (serial median)");
  time_row(out, 530, "cpc.exe -> cprime.exe", BUILD_COMPILER_US, max_us,
           t_compiler);
  time_row(out, 562, "cprime.exe -> cprime2.exe", BUILD_SELFHOST_US, max_us,
           t_selfhost);
  time_row(out, 594, "cpc.exe -> run.exe", BUILD_RUNNER_US, max_us, t_runner);

  text(out, 30, 634, 11, "#64748b", "400", "start",
       "Regenerate: build\\cprime.exe -o build\\status.exe tools\\status.c;"
       " build\\status.exe");

  fputs("</svg>\n", out);
  if (fclose(out) != 0) return 1;
  return 0;
}
