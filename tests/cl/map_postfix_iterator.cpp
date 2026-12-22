template <typename T>
class MiniMap
{
public:
  class iterator
  {
  public:
    iterator operator++(int)
    {
      iterator old(*this);
      return old;
    }
  };
};

int main()
{
  MiniMap<int>::iterator it;
  it++;
  return 0;
}
