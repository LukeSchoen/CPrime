struct Payload {
  template <typename Callable>
  explicit Payload(const Callable &callable)
      : data(new Callable(callable)), invoke(&InvokeThunk<Callable>) {}

  template <typename Callable>
  static int InvokeThunk(void *pCallable) {
    return (*(Callable *)pCallable)();
  }

  void *data;
  int (*invoke)(void *);
};

int main() {
  int value = 6;
  Payload payload([value]() { return value + 1; });
  return payload.invoke(payload.data) == 7 ? 0 : 1;
}
