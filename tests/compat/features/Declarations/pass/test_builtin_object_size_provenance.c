/* Pointer and array object-size provenance must survive the lazy tracking
   path: pointers and arrays are tracked while ordinary scalar loads are not. */
int main(void)
{
  char buf[16];
  char *p = buf;
  if (__builtin_dynamic_object_size(buf, 0) != 16)
    return 1;
  if (__builtin_dynamic_object_size(p, 0) != 16)
    return 2;
  if (__builtin_object_size(buf, 0) != 16)
    return 3;
  if (__builtin_object_size(p, 0) != 16)
    return 4;
  return 0;
}
