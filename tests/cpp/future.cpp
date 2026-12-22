// Deferred async result states: value, void, reference, exception, member
// pointers, reference-wrapper arguments, and a dependent member result.
#include <functional>
#include <future>

struct Failure {
  int value;
  Failure(int value) : value(value) {}
};

int number;
int seven() { return 7; }
int fail() { throw Failure(37); }
int& number_reference() { return number; }
void set_number() { number = 19; }

struct Object {
  int value;
  int add(int& other) {
    value += ++other;
    return value;
  }
};

template <class T>
struct Worker {
  struct Node { int value; };
  Node node;
  Node* run(T& value, int increment) {
    node.value = value + increment;
    return &node;
  }
  int invoke(T& value) {
    auto result = std::async(std::launch::deferred, &Worker::run,
                             this, std::ref(value), 3);
    return result.get()->value;
  }
};

int main() {
  std::future<int> value = std::async(std::launch::deferred, seven);
  if (value.get() != 7 || value.valid()) return 1;

  std::future<void> empty = std::async(std::launch::deferred, set_number);
  empty.get();
  if (number != 19 || empty.valid()) return 2;

  std::future<int&> reference =
      std::async(std::launch::deferred, number_reference);
  reference.get() = 23;
  if (number != 23) return 3;

  std::future<int> failed = std::async(std::launch::deferred, fail);
  try {
    failed.get();
    return 4;
  } catch (const Failure& error) {
    if (error.value != 37) return 5;
  }

  Object object = {7};
  int argument = 2;
  std::future<int> member = std::async(std::launch::deferred, &Object::add,
                                       std::ref(object), std::ref(argument));
  if (member.get() != 10 || object.value != 10 || argument != 3) return 6;

  argument = 4;
  Worker<int> worker;
  return worker.invoke(argument) == 7 ? 0 : 7;
}
