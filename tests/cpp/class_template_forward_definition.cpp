// A frozen class-template scope may capture a forward-declared template symbol.
// Its later definition must replace that template in place so instances built
// through the captured scope have the defined members.
template <class T>
struct Entry;

template <class T>
struct Pool {
  Entry<T>* entries;
  Entry<T>& at() { return *entries; }
};

template <class T>
struct Entry {
  T key;
};

int main() {
  Entry<int> entry = {7};
  Pool<int> pool = {&entry};
  return pool.at().key == 7 ? 0 : 1;
}
