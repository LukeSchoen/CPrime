// One function-template specialization in this translation unit.  Another
// object instantiates a different specialization of the same member; their
// linker names must stay distinct even though each unit saw only one instance.
template <class T>
struct ShapeSize
{
  static int Size()
  {
    return sizeof(T);
  }
};

extern "C" int separate_use_size()
{
  return ShapeSize<char>::Size();
}
