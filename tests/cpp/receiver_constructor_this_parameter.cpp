struct InlineWidget {
  int value;
  InlineWidget(int seed) { this->value = seed; }
  ~InlineWidget(int *out) { *out += this->value; }
};

void InlineWidget_constructor(struct InlineWidget *this, int seed);
void InlineWidget_destructor(struct InlineWidget *this, int *out);

struct ScopedTracker {
  int value;
  ScopedTracker(int seed);
  ~ScopedTracker(int *out);
};

ScopedTracker::ScopedTracker(int seed) { this->value = seed; }
ScopedTracker::~ScopedTracker(int *out) { *out += this->value; }

void ScopedTracker_constructor(struct ScopedTracker *this, int seed);
void ScopedTracker_destructor(struct ScopedTracker *this, int *out);

int main() {
  return 0;
}
