/* A base-class initializer names its class template through a namespace that
   is only reachable from an enclosing one: `date_time::date<...>` written
   inside `namespace boost` names `boost::date_time::date<...>`.  Joining the
   written qualifier with the template name instead produced a token no
   declaration carries, so the initializer was dropped and the base subobject
   was default-initialized, which the base class cannot do. */
// EXPECT_EXIT: 0

namespace boost {

namespace date_time {

template <class T, class Calendar>
class date {
public:
  typedef typename Calendar::rep rep;
  date(int y, int m, int d): days_(Calendar::day_number(y, m, d)) {}
protected:
  explicit date(rep days): days_(days) {}
  rep days_;
};

}

namespace gregorian {

struct calendar {
  typedef int rep;
  static int day_number(int y, int m, int d) { return (y * 100 + m) * 100 + d; }
};

class date: public date_time::date<date, calendar> {
public:
  date(): date_time::date<date, calendar>(calendar::day_number(1, 1, 1)) {}
  date(int y, int m, int d): date_time::date<date, calendar>(y, m, d) {}
  int serial() const { return days_; }
};

}

}

int main() {
  boost::gregorian::date written(2020, 3, 4);
  boost::gregorian::date defaulted;
  if (written.serial() != 20200304) return 1;
  if (defaulted.serial() != 10101) return 2;
  return 0;
}
