/*
 * status.c - write the current cprime goal progress as SVG.
 *
 * Update the goal measures below from the gate reports, then regenerate
 * status.svg:
 *
 *   build\cprime.exe -o build\status.exe tools\status.c
 *   build\status.exe
 */

#include <stdio.h>
#include <stdarg.h>

#define CENSUS_COMPILE         2160u
#define CENSUS_LINK            2100u
#define CENSUS_TOTAL           2183u
#define CL_DIRECT_PASS         171u
#define CL_DIRECT_TOTAL        171u

#define WIDTH                  1000
#define HEIGHT                 484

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

static void goal(FILE* out, int y, const char* name, const char* detail,
                 const char* status, const char* color) {
  text(out, 52, y, 18, "#f8fafc", "600", "start", name);
  text(out, 350, y, 15, "#94a3b8", "400", "start", detail);
  text(out, 948, y, 15, color, "700", "end", status);
}

int main(void) {
  FILE* out;
  char cl_detail[160];

  out = fopen("status.svg", "wb");
  if (!out) return 1;

  sprintf(cl_detail, "%u / %u files compile; runtime acceptance open",
          CL_DIRECT_PASS, CL_DIRECT_TOTAL);

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
  fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1000\" "
        "height=\"484\" viewBox=\"0 0 1000 484\" role=\"img\" "
        "aria-label=\"cprime goal progress\">\n", out);
  fputs("<style>text{font-family:'Segoe UI',Arial,sans-serif}</style>\n", out);
  rect(out, 0, 0, WIDTH, HEIGHT, 0, "#0b1220");

  text(out, 30, 58, 44, "#f8fafc", "700", "start", "cprime");
  text(out, 970, 54, 17, "#94a3b8", "700", "end", "GOAL STATUS");

  panel(out, 30, 80, 940, 150);
  text(out, 52, 112, 22, "#f8fafc", "700", "start",
       "C++17 compatibility");
  text(out, 948, 112, 16, "#fbbf24", "700", "end", "IN PROGRESS");
  coverage_row(out, 145, "compile", CENSUS_COMPILE, CENSUS_TOTAL);
  coverage_row(out, 190, "link", CENSUS_LINK, CENSUS_TOTAL);

  panel(out, 30, 250, 940, 204);
  goal(out, 288, "CL replacement", cl_detail, "IN PROGRESS", "#fbbf24");
  goal(out, 332, "Fused compiler path", "G7.1: compile path not unified",
       "OPEN", "#f87171");
  goal(out, 376, "Pedantic lane",
       "slow/optional verification quarantined and disabled",
       "DISABLED", "#94a3b8");
  goal(out, 420, "Self-host fixpoint",
       "cprime2/cprime3 identical; focused behavior green",
       "PASS", "#4ade80");

  fputs("</svg>\n", out);
  if (fclose(out) != 0) return 1;
  return 0;
}
