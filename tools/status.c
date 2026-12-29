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

/*
 * Current measures.  Change these values after a reviewed gate run and
 * regenerate status.svg; keep the image and readme.md in sync.
 */
#define C_PASS                 15u
#define C_TOTAL                15u
#define CPP_PASS               232u
#define CPP_TOTAL              232u
#define BEHAVIOR_PASS          247u
#define BEHAVIOR_TOTAL         247u
#define ORACLE_VERIFIED        220u
#define ORACLE_NOT_VERIFIABLE  12u
#define CL_REGRESSIONS_PASS    101u
#define CL_REGRESSIONS_TOTAL   101u
#define CORE_GATES_PASS        23u
#define CORE_GATES_TOTAL       23u
#define CENSUS_COMPILE         1641u
#define CENSUS_LINK            1552u
#define CENSUS_TOTAL           2183u
#define CENSUS_TIMEOUTS        0u
#define CENSUS_CRASHES         0u
#define SELF_OLD_US            1662881u
#define SELF_CLANG_US          1095570u
#define CL_DIRECT_PASS         171u
#define CL_DIRECT_TOTAL        171u

#define WIDTH                  1200
#define HEIGHT                 780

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
                 const char* fill, const char* stroke) {
  emit(out, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" "
            "fill=\"%s\" stroke=\"%s\" stroke-width=\"1\"/>\n",
       x, y, w, h, radius, fill, stroke);
}

static void text(FILE* out, int x, int y, int size, const char* fill,
                 const char* weight, const char* anchor, const char* value) {
  emit(out, "<text x=\"%d\" y=\"%d\" font-size=\"%d\" fill=\"%s\" "
            "font-weight=\"%s\" text-anchor=\"%s\">%s</text>\n",
       x, y, size, fill, weight, anchor, value);
}

static void panel(FILE* out, int x, int y, int w, int h) {
  rect(out, x, y, w, h, 14, "#1e293b", "#334155");
}

static void progress(FILE* out, int x, int y, int w, int h,
                     unsigned percent, const char* color) {
  int fill = (int)((w * (percent > 1000u ? 1000u : percent)) / 1000u);
  rect(out, x, y, w, h, h / 2, "#334155", "#334155");
  if (fill > 0) rect(out, x, y, fill, h, h / 2, color, color);
}

static void pill(FILE* out, int x, int y, int w, const char* value,
                 const char* fill, const char* color) {
  rect(out, x, y, w, 25, 12, fill, fill);
  text(out, x + w / 2, y + 18, 12, color, "700", "middle", value);
}

static void goal(FILE* out, int y, const char* name, const char* detail,
                 const char* state, int done) {
  text(out, 52, y, 16, "#f8fafc", "600", "start", name);
  text(out, 52, y + 18, 12, "#94a3b8", "400", "start", detail);
  pill(out, 438, y - 17, 130, state,
       done ? "#123b2d" : "#4a3512",
       done ? "#4ade80" : "#fbbf24");
}

static void rate(FILE* out, int y, const char* name, unsigned pass,
                 unsigned total) {
  char score[32];
  char percent[32];
  unsigned pm = total ? (pass * 1000u) / total : 0u;
  sprintf(score, "%u / %u", pass, total);
  sprintf(percent, "%u.%u%%", pm / 10u, pm % 10u);
  text(out, 630, y, 14, "#f8fafc", "600", "start", name);
  text(out, 1150, y, 14, "#cbd5e1", "600", "end", score);
  progress(out, 630, y + 10, 520, 8, pm, "#38bdf8");
  text(out, 1150, y + 34, 11, "#94a3b8", "400", "end", percent);
}

static void speed_row(FILE* out, int y, const char* name, const char* time,
                      int width) {
  rect(out, 280, y - 13, 620, 16, 8, "#334155", "#334155");
  rect(out, 280, y - 13, width, 16, 8, "#2dd4bf", "#2dd4bf");
  text(out, 50, y, 15, "#f8fafc", "600", "start", name);
  text(out, 922, y, 15, "#f8fafc", "700", "start", time);
}

int main(void) {
  FILE* out;
  char compile_rate[32], link_rate[32], behavior_rate[32];
  char old_time[32], clang_time[32], faster[32];
  char compile_value[32], compile_detail[80], link_detail[80];
  char behavior_value[32], behavior_detail[48], core_detail[48];
  char direct_detail[80], oracle_detail[80], stability_value[48];
  char stability_detail[48], speed_detail[160];
  unsigned compile_pm = permille(CENSUS_COMPILE, CENSUS_TOTAL);
  unsigned link_pm = permille(CENSUS_LINK, CENSUS_TOTAL);
  unsigned behavior_pm = permille(BEHAVIOR_PASS, BEHAVIOR_TOTAL);
  unsigned faster_pm =
      permille(SELF_OLD_US - SELF_CLANG_US, SELF_OLD_US);
  unsigned old_ms = (SELF_OLD_US + 500u) / 1000u;
  unsigned clang_ms = (SELF_CLANG_US + 500u) / 1000u;
  int old_width = 620;
  int clang_width = (int)((SELF_CLANG_US * (unsigned)old_width) / SELF_OLD_US);

  out = fopen("status.svg", "wb");
  if (!out) return 1;

  sprintf(compile_rate, "%u.%u%%", compile_pm / 10u, compile_pm % 10u);
  sprintf(link_rate, "%u.%u%%", link_pm / 10u, link_pm % 10u);
  sprintf(behavior_rate, "%u.%u%%", behavior_pm / 10u, behavior_pm % 10u);
  sprintf(old_time, "%u.%03u s", old_ms / 1000u, old_ms % 1000u);
  sprintf(clang_time, "%u.%03u s", clang_ms / 1000u, clang_ms % 1000u);
  sprintf(faster, "%u.%u%% faster", faster_pm / 10u, faster_pm % 10u);
  sprintf(compile_value, "%s compile", compile_rate);
  sprintf(compile_detail, "%u / %u compile; %u link",
          CENSUS_COMPILE, CENSUS_TOTAL, CENSUS_LINK);
  sprintf(link_detail, "%u / %u link (%s)", CENSUS_LINK, CENSUS_TOTAL,
          link_rate);
  sprintf(behavior_value, "%u / %u", BEHAVIOR_PASS, BEHAVIOR_TOTAL);
  sprintf(behavior_detail, "%s pass rate", behavior_rate);
  sprintf(core_detail, "%u / %u sections",
          CORE_GATES_PASS, CORE_GATES_TOTAL);
  sprintf(direct_detail, "%u / %u direct compiles; acceptance open",
          CL_DIRECT_PASS, CL_DIRECT_TOTAL);
  sprintf(oracle_detail, "cpc oracle (%u verified, %u N/A)",
          ORACLE_VERIFIED, ORACLE_NOT_VERIFIABLE);
  sprintf(stability_value, "%u timeouts", CENSUS_TIMEOUTS);
  sprintf(stability_detail, "%u crashes; 5 s limit", CENSUS_CRASHES);
  sprintf(speed_detail,
          "Clang-built cprime is %s. Both host builds emit "
          "byte-identical objects.", faster);

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", out);
  fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1200\" "
        "height=\"780\" viewBox=\"0 0 1200 780\" role=\"img\" "
        "aria-label=\"cprime compiler status\">\n", out);
  fputs("<style>text{font-family:'Segoe UI',Arial,sans-serif}</style>\n", out);
  rect(out, 0, 0, WIDTH, HEIGHT, 0, "#0f172a", "#0f172a");

  text(out, 30, 52, 34, "#f8fafc", "700", "start", "cprime");
  text(out, 165, 50, 17, "#94a3b8", "400", "start",
       "C and C++17 compiler for 64-bit Windows");
  text(out, 1170, 50, 12, "#64748b", "600", "end",
       "CURRENT STATUS");

  panel(out, 30, 78, 270, 104);
  text(out, 50, 103, 12, "#94a3b8", "700", "start", "CORE GATES");
  text(out, 50, 139, 29, "#4ade80", "700", "start", "PASS");
  text(out, 50, 162, 13, "#cbd5e1", "400", "start", core_detail);

  panel(out, 320, 78, 270, 104);
  text(out, 340, 103, 12, "#94a3b8", "700", "start", "BEHAVIOR TESTS");
  text(out, 340, 139, 29, "#f8fafc", "700", "start", behavior_value);
  text(out, 340, 162, 13, "#cbd5e1", "400", "start", behavior_detail);

  panel(out, 610, 78, 270, 104);
  text(out, 630, 103, 12, "#94a3b8", "700", "start", "CENSUS COVERAGE");
  text(out, 630, 139, 26, "#60a5fa", "700", "start", compile_value);
  text(out, 630, 162, 13, "#cbd5e1", "400", "start", link_detail);

  panel(out, 900, 78, 270, 104);
  text(out, 920, 103, 12, "#94a3b8", "700", "start", "STABILITY");
  text(out, 920, 139, 27, "#4ade80", "700", "start", stability_value);
  text(out, 920, 162, 13, "#cbd5e1", "400", "start", stability_detail);

  panel(out, 30, 204, 555, 330);
  text(out, 52, 236, 13, "#94a3b8", "700", "start", "GOALS");
  goal(out, 274, "Correctness gates", "core suite and CL regressions pass",
       "DONE", 1);
  goal(out, 317, "Self-host fixpoint", "cprime2 == cprime3",
       "DONE", 1);
  goal(out, 360, "TCC seed bootstrap", "TCC -> cprime1 -> cprime2",
       "DONE", 1);
  goal(out, 403, "Clang host build", "identical object; round trip passes",
       "DONE", 1);
  goal(out, 446, "C++17 compatibility", compile_detail,
       "IN PROGRESS", 0);
  goal(out, 489, "CL replacement", direct_detail,
       "IN PROGRESS", 0);

  panel(out, 605, 204, 565, 330);
  text(out, 630, 236, 13, "#94a3b8", "700", "start", "TEST PASS RATES");
  rate(out, 270, "C behavior corpus", C_PASS, C_TOTAL);
  rate(out, 323, "C++ behavior corpus", CPP_PASS, CPP_TOTAL);
  rate(out, 376, oracle_detail, ORACLE_VERIFIED, ORACLE_VERIFIED);
  rate(out, 429, "CL regressions", CL_REGRESSIONS_PASS,
       CL_REGRESSIONS_TOTAL);
  rate(out, 482, "Core gate sections", CORE_GATES_PASS, CORE_GATES_TOTAL);

  panel(out, 30, 554, 1140, 176);
  text(out, 52, 586, 13, "#94a3b8", "700", "start",
       "SELF-COMPILE SPEED (MEDIAN, src/pm.c)");
  speed_row(out, 625, "cprime built by cprime_old", old_time, old_width);
  speed_row(out, 665, "cprime built by Clang", clang_time, clang_width);
  text(out, 52, 707, 14, "#cbd5e1", "400", "start", speed_detail);

  text(out, 30, 762, 11, "#64748b", "400", "start",
       "Source: required gates, tools/cltests.ps1 and -Gate clang. "
       "Regenerate: build/status.exe status.svg");
  fputs("</svg>\n", out);

  if (fclose(out) != 0) return 1;
  return 0;
}
