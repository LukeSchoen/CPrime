struct Editor {
  enum class Color { Default, Max };
  struct Language {
    static int run();
  };
};

int Editor::Language::run() {
  auto set = [](Color& color) { color = Color::Max; return color; };
  Color color = Color::Default;
  return set(color) == Color::Max ? 0 : 1;
}

int main() {
  return Editor::Language::run();
}
