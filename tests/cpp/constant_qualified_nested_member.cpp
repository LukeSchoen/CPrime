namespace outer {
struct Holder {
  enum { mask = 0x10 };
};
}

static_assert(outer::Holder::mask == 0x10);

int main() { return outer::Holder::mask != 0x10; }
