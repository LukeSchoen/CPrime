/* A function-local enum is usable from a local class body.  The class member
   bodies are lowered after the function scope is gone, so a qualified use
   `State::NEW` in a data-member initializer and in a member function body must
   still reach the enumerator - for a scoped enum and for an unscoped one. */
int main()
{
  enum class State : int { NEW, OPEN, CLOSED };
  enum Plain { RED = 4, GREEN = 5 };
  struct Cell
  {
    State state = State::NEW;
    Plain plain = Plain::GREEN;
    int open() const { return (int)State::OPEN; }
  };
  Cell cell;
  if ((int)cell.state != 0) return 1;
  if ((int)cell.plain != 5) return 2;
  if (cell.open() != 1) return 3;
  return 0;
}
