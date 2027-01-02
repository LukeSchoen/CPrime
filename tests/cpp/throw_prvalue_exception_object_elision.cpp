static int constructed;

struct Error {
  const Error* self;
  Error() : self(this) { ++constructed; }
  Error(const Error&) = delete;
};

static Error make_error() { return Error(); }

int main() {
  Error value = make_error();
  if (value.self != &value || constructed != 1) return 1;
  try {
    throw make_error();
  } catch (const Error& error) {
    if (error.self != &error || constructed != 2) return 2;
  }
  return 0;
}
