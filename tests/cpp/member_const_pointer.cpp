// Constness of the object containing a pointer member qualifies the pointer
// itself, not the object reached through `->`.  The pointee's own type decides
// whether a member call through that pointer is const.
extern "C" int printf(const char*, ...);

struct Map {
  int kind() { return 10; }
  int kind() const { return 11; }
};

struct Game {
  Map* map;
};

struct MonsterType {
  int strength() { return 20; }
};

struct Monster {
  MonsterType* type;
};

int throughGame(const Game* game) {
  return game->map->kind();
}

int throughMonster(const Monster* monster) {
  return monster->type->strength();
}

int main() {
  Map map;
  Game game;
  MonsterType type;
  Monster monster;
  game.map = &map;
  monster.type = &type;

  const Game* constGame = &game;
  const Monster* constMonster = &monster;
  const Map* constMap = &map;

  printf("%d %d %d %d %d\n", game.map->kind(), throughGame(constGame),
         monster.type->strength(), throughMonster(constMonster),
         constMap->kind());
  return throughGame(constGame);
}
