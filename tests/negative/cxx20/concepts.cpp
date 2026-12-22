// C++20 concepts are out of set (compatibility.md, "Out of set"): the fence has
// to be a located diagnostic (G3.3, G5.4).
template <class T>
concept Small = sizeof(T) <= 4;

int main() { return 0; }
