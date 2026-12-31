# Support rules: what falls when blocks are destroyed

_2026-12-31. Max picked approach B. Max writes the code; Claude guides and reviews._

## Why

Destruction is Rubble & Rule's hook. Today `FindUnsupported` only asks whether a block
connects to y = 0, so a cut bridge hangs in the air, and any severed piece over 4,096
blocks floats.

## The rule

Every solid block has a **cost**: how far it is from solid support.

- A solid block at y = 0 costs 0.
- Moving **up** onto a solid block adds 0. Moving **sideways or down** adds 1.
- A block's cost is its cheapest route from the ground.
- **Span:** in a straight line along X or Z, if the gap between two cost-0 blocks is
  filled with solid blocks and is at most `MaxSpan` long, the whole gap costs 0.
- New cost-0 blocks can support more blocks and spans, so repeat until nothing changes.
- A block falls if its cost is more than `MaxOverhang`.

Water is not solid, so it holds nothing up. The map's edges hold nothing up either.

```cpp
struct SupportRules
{
    int MaxOverhang = 3;   // held at one end
    int MaxSpan = 24;      // held at both ends
};

std::vector<glm::ivec3> FindUnstable(const World& world, const SupportRules& rules);
```

It checks the whole map. Results come out in a fixed order (z, y, x), using integers only.

## Approaches

- **A, one overhang limit:** rejected. Cutting a legal bridge in the middle drops nothing,
  because no block gets further from its own bank.
- **B, overhang and span limits:** chosen.
- **C, stress simulation:** rejected. Hard to tune, explain and keep deterministic.

## What a throwaway test showed (Release, not in the repo)

| Case | Result with 3 / 24 |
|---|---|
| 18x18 keep, bottom layer cut | 9,396 fall |
| 20-long, 4-wide bridge, intact | 0 fall |
| Same bridge, one block removed | 0 fall |
| Same bridge, cut across the middle | 52 of 76 fall, 3-long stubs stay |
| Checking again after they fall | 0 fall, so one pass is enough |
| Same bridge, `MaxSpan` 19 | 56 fall while it is intact: too long to stand |
| Generated 192, 256 and 320 maps | 0 fall |
| 256 map with `MaxOverhang` 2 | 6,350 fall: the trees. 3 is the lowest usable value |
| 48-long tunnel through a hill, 24 wide / 26 wide | 0 fall / 11,520 fall |
| Simple version's time, 192 / 256 / 320 | 127 / 251 / 395 ms: too slow, hence step 4 |

On the 256 map only 136,174 of 1,446,606 solid blocks (9%) are not standing on a solid
column down to y = 0. Finding them took 2.8 ms.

## Steps

1. Large pieces fall: remove the cap's effect from `FindUnsupported`, test first.
2. `FindUnstable` with the overhang limit only, simple whole-map version.
3. Add spans.
4. Fast version, checked against the simple one, which moves into the tests.
5. Sandbox uses it, tune by eye, then delete `FindUnsupported`.

## Not included

Falling motion and debris, block strength by material, diagonal spans, and damage from
falling blocks.

## Known limits

- One `MaxSpan` covers both bridges and tunnels. If 24 is right for bridges but too strong
  for tunnels, they need separate numbers.
- A diagonal bridge gets no span support.
- Every check covers the whole map, so a map with illegal blocks loses them on the first
  blast anywhere. Map generators need a test that a new map has none.
