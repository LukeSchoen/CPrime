// The first call to an auto-return function template can be the right operand
// of a larger expression.  Deducing its body is a speculative emission and must
// restore the caller's parked left operand; otherwise `a + templated(b)` loses
// `a` while `a - templated(b)` (reusing the instance) does not.
extern "C" int printf(const char*, ...);

template<typename T>
inline auto half(const T& value)
{
  return (T)value * (T)0.5;
}

struct Car
{
  float angle;
  void SetAngle(const float& value) { angle = value; }
};

float addStep(Car* car, float amount)
{
  car->SetAngle(car->angle + half(amount));
  return car->angle;
}

float subStep(Car* car, float amount)
{
  car->SetAngle(car->angle - half(amount));
  return car->angle;
}

int main()
{
  Car car;
  car.angle = 10.0f;
  float added = addStep(&car, 2.0f);
  float subtracted = subStep(&car, 2.0f);
  printf("%.1f %.1f\n", added, subtracted);
  return 0;
}
