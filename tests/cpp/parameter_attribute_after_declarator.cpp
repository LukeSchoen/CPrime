struct Result {
  int value;
};

static void record(int value __attribute__((aligned(8))),
                   Result *out __attribute__((unused)),
                   int extra __attribute__((section("cpc_param_attr")))) {
  out->value = value + extra;
}

void report(const char *format __attribute__((format(printf, 1, 2))), ...);

void install(void (*handler)(const char *format, ...)
             __attribute__((noreturn, format(printf, 1, 2))));

int main() {
  Result result;
  result.value = 0;
  record(5, &result, 2);
  return result.value == 7 ? 0 : 1;
}
