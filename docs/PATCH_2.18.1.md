# 2.18.1 patch notes (draft, not posted)

Title: Update 2.18.1: The Forest No Longer Freezes

[p][b]The forest freeze is fixed.[/b] A little while after you walked into the forest, the game could stop for half a minute or longer before it carried on. The forest was checking every blade of grass as if it were a wall. It doesn't any more.[/p]
[p]If you ran into this and thought the game had crashed, please try the forest again. And if anything still goes wrong, leave a comment here. I read them all.[/p]

## Measured (packaged builds, Walt's PC, 2026-12-17)
- 2.18.0: 23-24 s freeze about 10-20 s after every forest entry, with or without a warm shader cache.
- 2.18.1: one 2.3-2.6 s pause right after arriving. Solid instances 940,716 -> 283,441; all 1,390,993 plants still there.
- Same walks end in the same place in both builds; Eclipse door walked into and entered on a first-run shader cache.
- Not shown: that this is the crash Lone Wolf reported at the Eclipse door on 2026-12-14.
