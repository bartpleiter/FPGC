---
title: GPU part 2 - Sprites
date: 2026-11-30T02:00:00
authors:
  - name: Bart Pleiter
    link: https://github.com/bartpleiter
tags: [GPU]
---

Tiles are great for text and for the levels of a game, but they can only be at fixed positions on a grid. A game also needs things that move freely over the background: the player, enemies, bullets. On the NES, those are sprites. A few FPGC versions ago I added sprites to the GPU, but that design was unstable and I removed it again. This post is about bringing them back but now properly, how the NES did sprites, and how drawing a line at a time made it possible to drop the NES's famous sprite limit.

<!--more-->

## What sprites are

A sprite is a small picture made of tiles, with its own position on the screen, independent of the grid of the background. The NES has 64 of them. Each sprite is 4 bytes in a small memory of its own (the OAM, object attribute memory):

- its position, X and Y
- which tile it shows
- its palette (one of 4 for sprites)
- whether it's flipped horizontally or vertically, so a character can walk left and right with the same tiles
- whether it's in front of or behind the background

All sprites are 8 × 8 pixels, or all 8 × 16. Pixel value 0 is transparent, just like in the tiles, so a sprite doesn't have to be square to look right. Moving a sprite only means changing its position, which is a lot cheaper than redrawing a part of the background.

## The NES's limit: 8 per line

The NES has one big limit: it shows at most 8 sprites on the same line. A 9th sprite on that line simply isn't drawn. This is why NES games flicker when many enemies are on the same height: the game changes the order of the sprites every frame, so each one is missing in some frames instead of always the same one disappearing.

The reason is the way the NES draws its picture, pixel by pixel, just in time. During the short pause at the end of each line, it looks for the sprites on the next line, and loads the patterns of the first 8 it finds into 8 sets of shift registers. Then, while the line is shown, each set shifts out its pixels when the line reaches its sprite's position. More sprites per line would need more sets of registers, and more time to load them in the pause, and in 1983 that was too expensive.

## Sprites in the FSX

In the [previous post](../gpu-tile-rendering/) I explained how the FSX draws the whole picture line one line ahead into a line buffer, in layers, from back to front. Sprites fit in perfectly as the middle layer: after the background, the renderer goes through all 64 sprites, and each sprite that is on the line writes its pixels into the line buffer, over the background. Then the window is drawn over everything.

A sprite on the line costs only a few clock cycles per pixel, and a line has plenty of time: even all 64 sprites at full size on the same line are drawn well within the time of one line. So the FSX has no limit per line at all, and no flicker.

This is my sprite design of the FSX, compared with the NES:

| | NES | FSX |
| --- | --- | --- |
| Number | 64 | 64 |
| Per line | at most 8 | all 64 |
| Size | 8 × 8 or 8 × 16, for all sprites | 8 × 8 or 16 × 16, per sprite |
| Palettes | 4 for sprites | 16 for sprites |
| Flips, behind the background | yes | yes |
| Position | 0 to 255, so a sprite can't move smoothly out of the left edge | -512 to 511, so a sprite can be partly off the screen on every side |
| Hit and overflow flags | yes | no |

Each sprite is two words in the sprites memory: the first with its X and Y position, the second with the tile, the palette and the flags. Moving a sprite only means writing its first word. A 16 × 16 sprite is four tiles: the tile it names, the next one, and the two tiles 16 further. So if the pattern table is drawn as a sheet of 16 tiles wide, a 16 × 16 character is simply a square of 2 × 2 tiles in that sheet.

There is no bit to turn a sprite off: a sprite that isn't needed is moved off the screen. The NES's flags for a hit of sprite 0 and for more than 8 sprites on a line are gone as well: a hit was mostly used as a timer for split screens, which the FSX can do with its scroll registers, and software that moves the sprites knows where they are, so it can check collisions itself.

The test pattern of the previous post has a few sprites for each of these features. Most of them are characters of the font: a character's tile is opaque, so as a sprite it is a small square with a character on it. Below is a part of it, enlarged: an F in all four combinations of flips, the sprites 0, 1 and 2 on top of each other, and two squares of 16 × 16, which are explained in the next section. The rest of the test pattern has squares partly off the screen at every corner and edge, and one under the bar of the window.

![Sprites in the test pattern: an F in all four flips, sprites 0, 1 and 2 overlapping, and two squares of 16 × 16](/images/gpu-sprites.png "Sprites in the test pattern: an F in all four flips, sprites 0, 1 and 2 overlapping, and two squares of 16 × 16")

## Order, and behind the background

When two sprites overlap, the one with the lower number is in front. With drawing from back to front, that comes for free: the renderer draws sprite 63 first and sprite 0 last, so sprite 0 ends up on top.

A sprite can also be behind the background. Then it only shows where the background is transparent, for example a character that walks behind a fence or through a door. For that, the renderer must know where the background was opaque, even after another sprite has written over that pixel. So the line buffer keeps one extra bit per pixel: whether the background is opaque there. The background sets it, and sprites leave it alone. A pixel of a sprite that is behind the background is only written where that bit is 0.

The NES has a famous quirk here. It first picks the front-most sprite per pixel, and only then looks at whether that sprite is behind the background. So a sprite that is behind the background, but has a lower number, hides a sprite that is in front of it: where the background is opaque, you see the background, even though the other sprite should have been in front of it. Some games used this on purpose, for example to let a mushroom rise out of a block in Super Mario Bros. 3. With painting from back to front, the FSX gives the result you would expect instead:

| Where | Sprite 3, behind the background | Sprite 4, in front | NES | FSX |
| --- | --- | --- | --- | --- |
| the background is opaque | opaque | opaque | background | sprite 4 |
| the background is transparent | opaque | opaque | sprite 3 | sprite 3 |

In the picture below, the orange square is sprite 3, behind the background, and the magenta square is sprite 4. On the right, without the background, the orange square is simply in front of the magenta one. On the left, with the background, the grid's lines are opaque, and the orange square is only drawn between them. Where the two squares overlap, the magenta square shows on those lines: on the horizontal line, that is its white outline, and on the vertical line its fill. Between the lines, the orange square is drawn over the magenta one, including its outline on the left. It looks odd, but it is exactly the rule: on every pixel where the background is opaque, the sprite in front wins.

![The orange square is behind the background but in front of the magenta square: with the background (left) and without (right)](/images/gpu-sprites-behind.png "The orange square is behind the background but in front of the magenta square: with the background (left) and without (right)")

## Simulation

![The renderer drawing the sprites of a line in GTKWave](/images/sim-fsx-sprites.png "The renderer drawing the sprites of a line in GTKWave")

Here you can see the renderer going through the sprites, from 63 down to 0. Most are not on the line and take only a few cycles each. The three that are on this line read their patterns, and write their pixels into the line buffer. It is a bit difficult to see due to the large amount of cycles it takes to render a part of the line, but you can still make out the sequence of sprite processing and how the line buffer gets updated.

## Next steps

With the tiles and sprites drawn into line buffers, we still need a way of getting the picture onto a monitor. The next post is about the video timing and sending the pixels via HDMI to the display.
