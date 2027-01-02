struct Member {
  int value;
  Member() : value(0) {}
  Member& operator=(const Member& other) {
    value = other.value;
    return *this;
  }
};

struct Text {
  Member member;
  Text() = default;
  Text(const char*) { member.value = 42; }
  Text& operator=(const Text&) = default;
};

Text destination;

int main() {
  destination = "converted";
  return destination.member.value == 42 ? 0 : 1;
}
