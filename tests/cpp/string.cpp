// cprime's shipped <string>: an owning `basic_string` over a `char_traits` and
// the inert allocator, with the four standard typedefs.  The program prints the
// behaviour at every step - the constructors, the size and element access, the
// mutations, `compare`/`substr`/`find`, and the free comparisons and `operator+`
// (including the character-first form a formatter writes).
//
// Two compiler mechanisms are exercised here beside the header, because both
// were found by this header and both are silent-wrong-answer bugs without a
// test: (a) a *default template argument* that names an earlier parameter
// (`class Traits = traits_of<CharT>`) is replayed with the argument bound
// rather than used as the stale placeholder type - before the fix, `size()`
// read whatever the unbound `char_traits` call happened to return; (b) an
// unqualified call to a member that is *overloaded* gathers the class's whole
// overload set, so a member calling a sibling declared later in the class
// (`compare` calling the four-argument `compare`) reaches the right one
// instead of the first symbol under that name.
extern "C" int printf(const char*, ...);

#include <string>

// (a) The traits-parameter shape: a class template whose second parameter
// defaults to a specialization of its first, used as a dependent type name in
// the constructor's body.
template <class CharT>
struct counted_traits {
  typedef CharT char_type;
  static unsigned long long length(const CharT* text) {
    unsigned long long n = 0;
    while (text[n] != (CharT)0) n++;
    return n;
  }
};

template <class CharT, class Traits = counted_traits<CharT> >
class counted {
 public:
  counted() : data_(0), size_(0) {}
  counted(const CharT* text) : data_(0), size_(0) {
    size_ = Traits::length(text);
    data_ = new CharT[size_ + 1];
    for (unsigned long long i = 0; i < size_; i++) data_[i] = text[i];
    data_[size_] = (CharT)0;
  }
  unsigned long long size() const { return size_; }
  const CharT* data() const { return data_; }

 private:
  CharT* data_;
  unsigned long long size_;
};

// (b) The overload shape: the one-argument member is declared first and the
// call inside it names the four-argument sibling declared after it.
class Slice {
 public:
  Slice(const char* text, unsigned long long size) : text_(text), size_(size) {}
  int compare(const Slice& other) const {
    return compare(0, size_, other.data(), other.size_);
  }
  int compare(unsigned long long pos, unsigned long long count,
              const char* text, unsigned long long n) const {
    unsigned long long mine = size_ - pos < count ? size_ - pos : count;
    unsigned long long theirs = n;
    unsigned long long common = mine < theirs ? mine : theirs;
    for (unsigned long long i = 0; i < common; i++) {
      if (text_[pos + i] != text[i]) return text_[pos + i] < text[i] ? -1 : 1;
    }
    if (mine == theirs) return 0;
    return mine < theirs ? -1 : 1;
  }
  const char* data() const { return text_; }
  unsigned long long size() const { return size_; }

 private:
  const char* text_;
  unsigned long long size_;
};

int main() {
  std::string text("abc");
  printf("%d %d %d %d\n", (int)text.size(), (int)text.length(), (int)text.empty(),
         (int)text.capacity() >= 3);

  text[1] = 'B';
  text.at(2) = 'C';
  printf("%s %c %c %c %c\n", text.c_str(), text[0], text[1], text[2], text.at(0));

  const std::string literal("hello");
  printf("%d %d %d %d\n", (int)(literal == "hello"), (int)("hello" == literal),
         (int)(literal != "hellp"), (int)(literal > "hell"));
  printf("%d %d %d\n", (int)literal.find('l'), (int)literal.find("lo"),
         (int)literal.find('z'));
  printf("%d %d\n", (int)literal.compare("hello"), (int)literal.compare("hellp"));

  std::string trimmed = literal.substr(1, 3);
  printf("%s %d\n", trimmed.c_str(), (int)trimmed.size());

  std::string built("x");
  built += "yz";
  built += '!';
  built.append("?");
  printf("%s %d\n", built.c_str(), (int)built.size());

  std::string joined = '[' + built + ']';
  printf("%s %d\n", joined.c_str(), (int)joined.size());

  std::string wide_source("word");
  std::wstring wide(L"wide");
  std::u16string u16(u"sixteen");
  std::u32string u32(U"thirtytwo");
  printf("%d %d %d %d\n", (int)wide_source.size(), (int)wide.size(),
         (int)u16.size(), (int)u32.size());
  printf("%c %d %d\n", wide[0], (int)u16[1], (int)u32[0]);

  std::string copy(wide_source);
  std::string moved(copy);
  moved.resize(6, '.');
  printf("%s %s %d\n", copy.c_str(), moved.c_str(), (int)moved.empty());
  moved.clear();
  printf("%d\n", (int)moved.empty());

  std::string iterated(literal.begin() + 1, literal.begin() + 4);
  std::string counted_pair("abcdef", 4);
  std::string filled(3, 'z');
  printf("%s %s %s\n", iterated.c_str(), counted_pair.c_str(), filled.c_str());

  counted<char> local("seven");
  counted<wchar_t> localw(L"wide");
  printf("%d %d\n", (int)local.size(), (int)localw.size());

  Slice a("abc", 3);
  Slice b("abd", 3);
  printf("%d %d %d\n", a.compare(b), b.compare(a), a.compare(a));
  std::string bounds("x");
  try {
    bounds.at(1);
    return 1;
  } catch (const std::out_of_range&) {
  }
  return 0;
}
