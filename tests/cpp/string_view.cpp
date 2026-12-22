// The shipped <string_view>: a non-owning view of characters.  It is the shape a
// parser or a logging call needs - construct from a literal or a (pointer, count)
// pair, ask `size`/`empty`/`data`, take a `substr`, trim with
// `remove_prefix`/`remove_suffix`, `find` and `compare`, and compare two views.
//
// The test stays inside the API CPrime's own <string_view> also provides, so the
// same source is a fair oracle.
#include <cstdio>
#include <string_view>

using std::string_view;

// A view is a two-word value: copying it copies the pointer and the length, and
// the bytes it points at are the caller's.
static int count_words(string_view text) {
  int words = 0;
  int in_word = 0;
  for (size_t i = 0; i < text.size(); i++) {
    int space = (text[i] == ' ');
    if (!space && !in_word) words++;
    in_word = !space;
  }
  return words;
}

int main() {
  string_view text("the quick brown fox");
  printf("%d %d %d\n", (int)text.size(), (int)text.empty(), count_words(text));
  printf("%c %c %c\n", text.front(), text.back(), text[4]);

  string_view word = text.substr(4, 5);
  printf("%s %d\n", word.data(), (int)word.size());
  printf("%s\n", text.substr(10).data());

  string_view trimmed("  padded  ");
  trimmed.remove_prefix(2);
  trimmed.remove_suffix(2);
  printf("%d %d %s\n", (int)trimmed.size(), (int)trimmed.empty(), trimmed.data());

  printf("%d %d %d\n", (int)text.find('q'), (int)text.find(string_view("brown")),
         (int)(text.find('z') == string_view::npos));
  printf("%d %d %d\n", text.compare(string_view("the quick brown fox")),
         text.compare(string_view("abc")),
         (int)(text == string_view("the quick brown fox")));
  printf("%d %d\n", (int)(word < text), (int)(trimmed != text));

  const char* raw = "mutable";
  string_view view(raw, 3);
  printf("%s %d\n", view.data(), (int)view.size());
  return 0;
}
