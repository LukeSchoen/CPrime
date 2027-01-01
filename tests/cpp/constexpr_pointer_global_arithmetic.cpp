constexpr int values[2][2] = {{1, 2}, {3, 4}};
constexpr const int *row = values[1];
constexpr const int *alias = row;
constexpr const int *past = alias + 2;

static_assert(alias[1] == 4);
static_assert(past - row == 2);

int main() {
  return alias[1] == 4 && past - row == 2 ? 0 : 1;
}
