struct Empty {};
extern Empty external_empty;

int calls;

void consume(Empty) { ++calls; }

int main() {
  consume(external_empty);
  return calls == 1 ? 0 : 1;
}
