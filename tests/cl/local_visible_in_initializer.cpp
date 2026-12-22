// The point of declaration follows the declarator, before the initializer.
float ResizeScale(float maxSide)
{
  float sizeMultiplier = sizeMultiplier = 640.0f / maxSide;
  return sizeMultiplier;
}

int main()
{
  return ResizeScale(320.0f) == 2.0f ? 0 : 1;
}
