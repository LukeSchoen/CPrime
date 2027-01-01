/* A class template whose member is a standard container keyed on the
   specialization itself leaves a chain of layouts waiting while the enclosing
   definition is open: `Tree<char>` is being defined, so its `coll` member
   replays `multimap<char,Tree<char>>`, whose stored `pair<char,Tree<char>>`
   has a `second` of the class under definition, and the container's nested
   entry class holds that pair.  Each of those stays incomplete until the one
   below it is finished.  Publishing the entry class while the pair was still
   deferred folded the unknown field size through as empty, so the container
   stored elements of the wrong size and the insert faulted, and the pair
   specialization never published its in-class members, so its move assignment
   was referenced and never emitted. */
// EXPECT_EXIT: 0

#include <map>
#include <utility>

template<class C>
struct Tree
{
  typedef std::multimap<C, Tree> coll;
  coll m_next;
};

int main()
{
  Tree<char> t;
  t.m_next.insert(typename Tree<char>::coll::value_type('a', Tree<char>()));
  if (t.m_next.size() != 1) return 1;
  if (t.m_next.begin()->first != 'a') return 2;
  /* The element the container stores is a pair, so it is strictly larger than
     the class it is keyed on once both layouts are finished. */
  if (sizeof(std::pair<char, Tree<char> >) <= sizeof(Tree<char>)) return 3;
  return 0;
}
