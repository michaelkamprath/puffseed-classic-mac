# Forward port: the seed planting sequence from the Minimal 64x4 version (v1.0.2)

The Minimal 64x4 version of Puffseed gained a planting sequence in v1.0.2 that shows what the collected motes are for. Bring it to the Macintosh port. I have played it on the real 64x4 and want the same sequence and the same order of sounds here. The rules of this repository's `AGENTS.md` apply.

## What happens today in this port

`level_won` in `core/game.c` plays the "rooted" phrase (or the winning phrase after the last level) at the moment the seed lands, hides the seed at once (`player_visible = 0`), and enters `PS_MODE_BLOOM`, where the plant rises and opens.

## What it should do

Between the landing and the plant, in this order:

1. **The seed stays visible and glides to the middle of the bed**, sideways only, about one 64x4 pixel per frame. A seed that landed at the bed's edge takes about a second.
2. **A ring of sparks leaves the seed.** Eight sparks, evenly spaced on a circle, each a small bright square (2 x 2 pixels on the 64x4). The circle is centred on the bed's middle, a few lines above the bed's top edge, so the resting seed is roughly in its middle.
3. **The ring spirals out and turns: slowly, then fast, then slowly again.** It grows from nothing to its full radius (30 pixels on the 64x4) over the first ten steps while already turning. It makes about 2.3 turns in all.
4. **The ring draws together while the seed sinks into the bed.** The radius shrinks back to nothing in ten steps, still turning, at the slow speed. With each step the seed is drawn 3 lines lower, and the bed's soil hides the part that is below its surface, so the seed disappears into the soil just as the sparks meet at one point.
5. **The sparks fade away where they met.** The 64x4 has no room for this and they simply vanish there; do a short fade here.
6. **The plant grows**, as it does now.

The creatures leave at the landing, as they do now. Everything else on the screen holds still during the sequence.

## Sound

The order matters; this is what I settled on after hearing it on hardware:

- **During the sparks:** the mote's chime, again and again, back to back, for as long as the ring is out. No chime is cut short.
- **When the plant starts to rise:** the spoken phrase ("rooted", or the winning phrase after the last level). It follows the last chime without cutting it off. It no longer plays at the landing.
- Use the existing sounds. Do not record or generate new ones.

## The 64x4's numbers, as a starting point

Positions are in the 64x4's 400 x 240 screen; convert them the way this port converts room data.

- Ring centre: the bed's middle in x; line 200 in y (the bed's top is at line 204 in every room, and a resting seed's picture starts near line 186).
- Seed's resting place before the sparks: its picture's left edge 20 pixels right of the bed's left edge (the bed is 64 wide, the seed's picture 24).
- The circle has 32 positions; the sparks are 4 positions apart and the ring advances one position per step.
- Turning phase: 74 steps. A step lasts `|37 - steps left| / 8 + 1` units, so 5 units at both ends and 1 in the middle. The radius grows by 3 pixels per step until it is 30.
- Closing phase: 10 steps of 5 units, the radius 3 pixels less and the seed 3 lines lower in each.
- The soil's surface, below which the seed is hidden: line 210.
- The whole sequence takes roughly 5 to 6 seconds on the 64x4 before the plant starts. Tune the unit so it feels the same here; judge by eye, not by the cycle count.

The 64x4 source is `Sparkle`, `SparkStep` and `Sparks` near the end of `src/puffseed.min64x4` in that repository at tag `v1.0.2`. Read it for the behaviour, but write this port's version in its own style: the 64x4 code is shaped by a shortage of memory (sparks drawn by inverting screen pixels, a shift-and-add multiply) that this port does not have.

## Where this port may do better

- Draw the sparks properly with the renderer; they should pass cleanly over the seed, the bed and the backdrop.
- A rounder, smoother ring if the frame rate allows more positions than 32.
- One open question for the owner, do not decide it yourself: the ring could show one spark per mote collected instead of always eight. Build it with eight, and say in your report how hard the other would be.

## What not to port

- The 64x4's new draft graphics (gusts of wind). This port's draft animation stays.
- The moved draft on the ridge of level 1 and anything about memory or lookup tables. Those were 64x4 constraints.

## Tests and report

- Add or extend a test that plants a seed and checks: the seed is still drawn after landing, sparks are on screen for a while and gone before the plant, the seed ends at the bed's middle and below the soil line, and the plant then grows as before.
- Check the sound order in the emulator's recording: chimes first, then the phrase, nothing cut.
- Run the existing tests; say which passed.
- Report what was only tested in the emulator, and anything about the look or the timing that the owner should judge on a real Mac.
- Update the README where it describes the end of a level.
- Do not commit or push. Stage the changes and suggest a commit message.
