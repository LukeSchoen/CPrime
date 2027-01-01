/* A class template whose member is a standard container keyed on the
   specialization itself.  The container's nested entry class is consumed as a
   template argument while the enclosing specialization is still incomplete, so
   the entry class body is parsed once and only its layout is completed later.
   Defining that nested class again from the owner's saved body re-entered its
   body and reported it `already defined`. */
// EXPECT_EXIT: 0

#include <map>

template <class charT> struct parse_tree {
  typedef std::multimap<charT, parse_tree> ptree_coll;
  typedef typename ptree_coll::value_type value_type;
  ptree_coll m_next_chars;
  short m_value;
};

int main() {
  parse_tree<char> tree;
  tree.m_value = 7;
  if (tree.m_next_chars.size() != 0) return 1;
  if (sizeof(parse_tree<char>) == 0) return 2;
  parse_tree<char> copy(tree);
  if (copy.m_value != 7) return 3;
  if (copy.m_next_chars.size() != 0) return 4;
  return 0;
}
