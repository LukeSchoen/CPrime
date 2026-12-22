struct MoveOnly
{
  MoveOnly(bool live = true) : value(live ? 7 : 0) {}
  MoveOnly(const MoveOnly &) = delete;
  MoveOnly &operator=(const MoveOnly &) = delete;

  MoveOnly(MoveOnly &&other) : value(other.value)
  {
    other.value = -1;
  }

  MoveOnly &operator=(MoveOnly &&other)
  {
    value = other.value;
    other.value = -1;
    return *this;
  }

  int value;
};

MoveOnly Make()
{
  MoveOnly result;
  return result;
}

int main()
{
  MoveOnly value = Make();
  return value.value == 7 ? 0 : 1;
}
