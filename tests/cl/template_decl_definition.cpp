template <typename T>
int function(const T& value);

template <typename T>
int function(const T& value) {
  return value;
}

int main() {
  return function(3);
}
