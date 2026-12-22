template<typename T, typename U = int>
int Sized(T &value) {
  return sizeof(T) + sizeof(U);
}

template<typename T, int Scale = 2>
int Scaled(T value) {
  return (int)value * Scale;
}

int main() {
  char value = 0;
  return Sized(value) == (int)(sizeof(char) + sizeof(int)) && Scaled(21) == 42
      ? 0 : 1;
}
