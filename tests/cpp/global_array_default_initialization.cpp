int constructed;

struct Item {
  int id;
  Item() : id(++constructed) {}
  Item(int value) : id(value) { ++constructed; }
  Item(const Item& other) : id(other.id) { ++constructed; }
};

static Item tail[4] = {41};
static Item grid[2][2] = {{51, 52}, {53}};
static Item flat[][2] = {71, 72, 73};

int main() {
  if (sizeof(flat) != 4 * sizeof(Item)) return 1;
  if (tail[0].id != 41 || tail[1].id != 2 || tail[2].id != 3 || tail[3].id != 4)
    return 2;
  if (grid[0][0].id != 51 || grid[0][1].id != 52
      || grid[1][0].id != 53 || grid[1][1].id != 8) return 3;
  if (flat[0][0].id != 71 || flat[0][1].id != 72
      || flat[1][0].id != 73 || flat[1][1].id != 12) return 4;
  return constructed == 12 ? 0 : 5;
}
