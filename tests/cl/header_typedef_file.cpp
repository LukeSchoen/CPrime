typedef struct _iobuf {
  int value;
} FILE;

typedef void FILE;

long long ftelli64(FILE *file);
void *_aligned_malloc(unsigned long long, unsigned long long);

#include <malloc.h>

int GlobalRead(void *, void *) {
  return 1;
}

struct Reader {
  static int Read(void *, void *) {
    return 2;
  }
  void Run() {
    FILE *file = nullptr;
    Read(nullptr, nullptr);
    ::GlobalRead(nullptr, nullptr);
    ftelli64(file);
    void *block = _mm_malloc(64, 64);
    _mm_free(block);
  }
};
