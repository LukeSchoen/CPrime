struct Other {
  int value;
};

// Seeing another operator+ first used to decorate the following Pair overload
// only in this translation unit, while the defining unit kept its plain name.
Other operator+(Other left, Other right) {
  return Other{left.value + right.value};
}

struct Pair {
  int value;
};

template <class Callable>
static int invokeSeparateLambda(Callable const &callable)
{
  return callable();
}

Pair operator+(Pair left, Pair right);

int choose(int value) {
  return value;
}

int choose(double value);

int separate_lambda_def(int value);
int separate_lambda_template_def(int value);

int separate_lambda_use(int value) {
  auto subtract = [value](int input) { return input - value; };
  return subtract(10) + separate_lambda_def(value);
}

int separate_lambda_template_use(int value) {
  auto subtract = [value]() { return 20 - value; };
  return invokeSeparateLambda(subtract);
}

// The same translation-unit-order trap for an ordinary overloaded function.
// This call is reachable and must bind the definition in separate_names_def.
int separate_user_value() {
  Pair left{2};
  Pair right{5};
  return (left + right).value + choose(2.5);
}

// An unresolved reference inside an unreachable function must not become a
// link error for an object whose other functions are needed.
extern void absent_in_image();
void separate_dead_path() {
  absent_in_image();
}
