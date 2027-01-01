struct node;

template <node* (node::*method)()>
struct member_tag {};

struct node {
  node* first(), second(member_tag<&node::first>);
};

int main() { return 0; }
