# The forest hub - the game grows by doors

*Walt, 2026-12-10:* "I want to keep growing this game forever until some part of it catches the
popular imagination. 100 GB here i come. I am starting to think that I want the game to start
in the forest and there will be a big door that says 'Walt's Office' which takes you into the
existing Sibelius game, and then there will be other doors in the forest that take you into yet
to be determined games. Walt getting AI powers and becoming Leonard Sibelius is one story, but I
want to have many stories in here and keep growing this game as AI models grow to give me more
options."

## The shape

- The game **starts in one large forest** - a wide open world to walk in.
- A **big door marked WALT'S OFFICE** stands in it: through it, the existing game, from its
  opening as it is now (the Sibelius story: Walt gets AI powers and becomes Leonard Sibelius).
- **Other doors** stand in the forest, marked and closed ("coming later"): each one becomes a
  new story or game as new models make more possible. Nothing behind them yet.
- Coming back out of the office returns you to the forest by its door.

## Decisions already made

- **One large forest, not many.** Walt: forests made with the kit "weren't different enough to
  matter". Generated once in the editor with the EasyBiomes kit and saved; World Partition
  streams it. Runtime generation is not used (it did not schedule in a cooked 5.7 build).
- **Size is not the constraint on Steam.** SteamPipe sends only changed 1 MB chunks: a 10 GB game
  updated in 105-172 MB (2.9.x). A forest that does not change costs nothing in later updates.
  Walt: "100 GB here i come."
- **Engine:** stay on UE 5.7 for now (5.8 is installed; moving the whole game is its own job).

## Steps

0. Room on drive C: (96% full on 2026-12-10): old packaged builds, the raw trailer recordings.
1. Restore the kit from the launcher's copy (VaultCache PCGBiome...V2/data/Content/EasyBiomes)
   into Content/EasyBiomes (gitignored, paid - never delete).
2. One large forest level: generate in the editor, keep the result, World Partition streaming.
   Package it and walk it in the packaged game before anything else depends on it.
3. The game starts there: the player arrives in the forest; the WALT'S OFFICE door leads into the
   existing opening; leaving the office returns to the forest.
4. More doors, closed, with signs.
5. The store page and description tell the new shape (forest of stories) once it ships.
