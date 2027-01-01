/* C++17 [streambuf] gives basic_streambuf the protected get and put areas:
   eback/gptr/egptr/gbump/setg and pbase/pptr/epptr/pbump/setp.  The runtime's
   <streambuf> published the virtual interface only, so
   boost/lexical_cast/detail/converter_lexical_streams.hpp:97
   (`using base_type::pptr;`) reported "no base member 'pptr' for using
   declaration" and boost/detail/basic_pointerbuf.hpp could not use
   setg/gptr/eback/egptr. */
#include <streambuf>

class pointerbuf : public std::streambuf
{
public:
  typedef std::streambuf base_type;
  using base_type::pbase;
  using base_type::pptr;
  using base_type::epptr;

  pointerbuf(char *data, int size) : first(data) { this->setp(data, data + size); }
  void put(char c)
  {
    if (this->pptr() == this->epptr()) return;
    *this->pptr() = c;
    this->pbump(1);
  }
  int size() const { return (int)(this->pptr() - this->pbase()); }
  const char *text() const { return first; }

private:
  char *first;
};

class readerbuf : public std::streambuf
{
public:
  readerbuf(const char *data, int size) { this->setg((char *)data, (char *)data, (char *)data + size); }
  char *next() const { return this->gptr(); }
  char *back() const { return this->eback(); }
  char *end() const { return this->egptr(); }
  void skip(int n) { this->gbump(n); }
};

int main()
{
  char storage[4];
  pointerbuf out(storage, 4);
  if (out.pptr() != out.pbase()) return 1;
  out.put('a');
  out.put('b');
  if (out.size() != 2) return 2;
  if (out.text()[0] != 'a' || out.text()[1] != 'b') return 3;

  readerbuf in("xyz", 3);
  if (in.next() != in.back()) return 4;
  if (in.end() - in.back() != 3) return 5;
  in.skip(2);
  if (in.next() - in.back() != 2) return 6;
  if (*in.next() != 'z') return 7;
  return 0;
}
