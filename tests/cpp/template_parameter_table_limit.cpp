template<class T0, class T1, class T2, class T3, class T4,
         class T5, class T6, class T7, class T8, class T9,
         class T10, class T11, class T12, class T13, class T14,
         class T15, class T16, class T17, class T18, class T19>
struct Twenty {
  static constexpr int count = 20;
};

template<class T0 = int, class T1 = T0, class T2 = T1, class T3 = T2,
         class T4 = T3, class T5 = T4, class T6 = T5, class T7 = T6,
         class T8 = T7, class T9 = T8, class T10 = T9, class T11 = T10,
         class T12 = T11, class T13 = T12, class T14 = T13,
         class T15 = T14, class T16 = T15, class T17 = T16,
         class T18 = T17, class T19 = T18>
struct Defaulted {
  typedef T19 type;
};

static_assert(sizeof(Defaulted<>::type) == sizeof(int), "default chain");

int main() { return Twenty<int, int, int, int, int, int, int, int, int, int,
                         int, int, int, int, int, int, int, int, int, int>::count != 20; }
