#include <locale>
#include <sstream>
#include <string>

class marker_facet : public std::locale::facet {
 public:
  static std::locale::id id;
  marker_facet() : std::locale::facet(0), value_(0) {}
  void value(int value) { value_ = value; }
  int value() const { return value_; }
 private:
  int value_;
};

std::locale::id marker_facet::id;

int main() {
  const std::locale& classic = std::locale::classic();
  if (!std::has_facet<std::ctype<char> >(classic)) return 1;
  if (!std::use_facet<std::ctype<char> >(classic).is(std::ctype_base::space, ' ')) return 2;
  std::ostringstream out;
  marker_facet* added = new marker_facet();
  added->value(7);
  std::locale extended(out.getloc(), added);
  out.imbue(extended);
  std::locale stream_locale = out.getloc();
  if (!std::has_facet<marker_facet>(stream_locale)) return 3;
  if (std::use_facet<marker_facet>(stream_locale).value() != 7) return 4;
  if (std::tolower('Q', out.getloc()) != 'q') return 5;
  std::string text = "ok";
  out << text;
  if (out.str() != "ok") return 6;
  return 0;
}
