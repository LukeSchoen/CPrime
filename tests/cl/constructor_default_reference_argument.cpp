struct Engine
{
  Engine(const int &speed = 120) : value(speed) {}

  int value;
};

int main()
{
  Engine engine;
  return engine.value == 120 ? 0 : 1;
}
