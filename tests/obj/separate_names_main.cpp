int separate_user_value();

extern "C" int separate_c_add_one(int value);

int main() {
  if (separate_user_value() != 14) return 1;
  if (separate_c_add_one(4) != 5) return 2;
  return 0;
}
