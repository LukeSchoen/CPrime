int separate_user_value();
int separate_lambda_use(int value);
int separate_lambda_template_def(int value);
int separate_lambda_template_use(int value);

extern "C" int separate_c_add_one(int value);

int main() {
  if (separate_user_value() != 14) return 1;
  if (separate_c_add_one(4) != 5) return 2;
  if (separate_lambda_use(3) != 20) return 3;
  if (separate_lambda_template_def(7) != 12) return 4;
  if (separate_lambda_template_use(3) != 17) return 5;
  return 0;
}
