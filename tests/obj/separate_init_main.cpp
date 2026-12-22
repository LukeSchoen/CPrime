template <class T>
struct ShapeSize
{
  static int Size()
  {
    return sizeof(T);
  }
};

struct MainCarrier
{
  int value;
  MainCarrier() : value(2) {}
};

static MainCarrier s_main_carrier;

extern "C" int separate_state_value();
extern "C" int separate_use_size();

int main()
{
  if (s_main_carrier.value != 2) return 1;
  if (separate_state_value() != 42) return 2;
  if (ShapeSize<double>::Size() != 8) return 3;
  if (separate_use_size() != 1) return 4;
  return 0;
}
