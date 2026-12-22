namespace z
{
enum class Format
{
  RGB,
  ARGB,
};

int pick(Format format);
}

int z::pick(Format format)
{
  switch (format)
  {
    case Format::ARGB: return 7;
    case Format::RGB: return 3;
  }
  return 0;
}

int main() { return z::pick(z::Format::ARGB) == 7 ? 0 : 1; }
