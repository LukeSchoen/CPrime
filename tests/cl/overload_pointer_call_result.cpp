// The pointer from an overloaded member call must survive temporary
// materialization and chained member access.
struct Tile {
  bool blocked;
};

struct Map {
  long get(int x, int y, int z);
  Tile *get(int x);
  int run();
};

Tile tiles[2];

long Map::get(int x, int y, int z)
{
  return x + y + z;
}

Tile *Map::get(int x)
{
  return x ? tiles : 0;
}

int Map::run()
{
  auto canStand = [&](int x)
  {
    Tile *tile = get(x);
    return tile && !tile->blocked;
  };
  return canStand(1) ? 0 : 1;
}

int main()
{
  Map map;
  return map.run();
}
