namespace Scope {
extern int value;
}

int ::Scope::value = 23;

int main() {
  return Scope::value == 23 ? 0 : 1;
}
