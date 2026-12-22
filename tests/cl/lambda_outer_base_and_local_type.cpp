struct Base {
  int value;
};

struct Scheduler {
  template <typename Callable>
  int Add(const Callable &payload) {
    using Result = int;
    auto wrapper = [=](int amount) -> int {
      return payload() + (Result)amount;
    };
    return wrapper(1);
  }
};

struct Game : Base {
  int Run() {
    Scheduler scheduler;
    return scheduler.Add([=]() { return value; });
  }
};

int main() {
  Game game;
  game.value = 6;
  return game.Run() == 7 ? 0 : 1;
}
