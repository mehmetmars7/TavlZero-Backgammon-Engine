# TavlZero x2

**Backgammon matches with gammons and the doubling cube**

x2 chooses checker plays, doubles, takes and passes at any score of a match up to 9 points. One network trained by self-play judges the positions. Mathematics adds the cube and the match score, and x1's race solver gives the winning chances once the sides have passed each other.

## Limited storage

Choose [the Light installation](../README.md#short-on-disk-space) to use the same small race model as the [browser game](https://mehmetmars7.github.io/tavlzero/). From `x1/` use `make -j4 light` instead of both make commands below. Then run from `x2/` with the virtual environment active.

```sh
python -m tavlx2 --profile light --standard 'XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:5:10'
```

In Python, use `Player(profile="light")`. Both Standard and Strong support Light. It replaces the large race tables with a 428 KiB model and small in-memory distributions, keeping the shared 36.4 MiB bearoff file. The x2 network still estimates gammons and backgammons. Light has no match benchmark yet.

## Install with tables

x2 uses the rules, input encoder and race solver of [x1](../x1) and has nothing to compile itself. Use 64-bit Linux, Python 3.10 or later, GCC with OpenMP, GNU Make, GMP and OpenSSL. From the repository root on Ubuntu:

```sh
sudo apt-get install g++ make libgmp-dev libssl-dev python3-venv
cd x1
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
make -j4 race
make -j4
cd ../x2
```

These compact race tables take 447 MiB and are enough to try x2. **For the strength reported below, build the full tables** with `make -j4 race-full` in `x1` (46.8 GiB, and extra space while building). With the compact tables 14% of 210 race moves were different. They cost 0.05% match chance per race move on average, and up to 3%. That can use up much of the lead shown below, so x2 prints a warning.

## Ask for a move or a cube decision

Give the XGID of a match position. With dice it answers with a move:

```sh
python -m tavlx2 'XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:5:10'
```

With `00` as dice it answers whether to double, and whether the other side should take:

```sh
python -m tavlx2 'XGID=-a-B-BD-B---bC---c-dbb--A-:0:0:1:00:2:1:0:5:10'
```

| Option | Meaning |
|---|---|
| `--standard` | The quicker version. Without it: Strong |
| `--device cpu` or `--device cuda` | Where the network runs |
| `--profile light`, `compact` or `full` | Browser race model or installed tables |
| `--json` | One JSON record per position |

Strong is made for a GPU, where a move took about 1.2 seconds in the match below. On a processor it can take many seconds, and `--standard` is quicker.

```python
from tavlx2 import START, Player

player = Player(strong=True)
move = player.play(START, (3, 1), away=(5, 5))                  # both sides need 5 points
cube = player.cube(move.board, away=(5, 5))                     # Black, before the roll
print(move.text, move.chance, cube.double, cube.take)
```

`away` is what White and Black still need. `cube` and `owner` describe the cube (owner 0 White, 1 Black, `None` in the middle), and `crawford=True` marks the Crawford game. All chances are chances to win the match.

## Results

| Test | Result | 95% range |
|---|---:|---:|
| Strong against Open Sage 3-ply, 996 matches to 5 points, luck removed | **50.54%** | 50.25% to 50.84% |
| The same matches, plain wins | 54.2% | 51.3% to 57.1% |
| Standard against Open Sage 3-ply, 700 matches to 5 points, luck removed | 50.20% | 49.87% to 50.53% |
| Strong on Open Sage's public 5-point benchmark (error rate, lower is better) | **0.296** | 0.254 to 0.339 |
| Standard on the same benchmark | 0.345 | 0.302 to 0.388 |

- **How this was measured:** all results come from the frozen research version of x2 with the full race tables. The matches ran on Linux with a GPU. The benchmark ran on macOS, on the processor. The package in this folder has been tested on Linux only, where it gives the same decisions apart from equal moves. It has not been tested on macOS.
- **The reported strength needs the full race tables.**
- The lead over Open Sage 3-ply is small and clear. The plain wins were helped by the dice.
- The 996 matches were fixed in number, and every one was replayed. The score was looked at twice on the way. Nothing was changed because of it.
- The times were not equal: about 1.2 seconds per move for x2 on a GPU, 0.2 for Open Sage on one processor core.
- These results say nothing about stronger levels of Open Sage or about other programs in direct play.
- Strong chose better moves than Standard in a separate test of 6,006 positions, by our own rollouts and by Open Sage's. The two have not played matches against each other.
- On the benchmark, Strong's error rate is 0.049 lower than Standard's (0.024 to 0.073). All of the gain is in the moves; the cube decisions are the same. Open Sage [publishes](https://www.bgsage.ai/botperformance/) 0.43 for its own 3-ply, 0.40 for XG Roller+, 0.31 for XG Roller++ and 0.18 for its strongest level. The range of Strong includes 0.31, so this does not show that it is better than XG Roller++. x2 has not played against XG.
- The benchmark has 17,892 positions. Its answers come from Open Sage, which can favour that program. For 30 of Strong's moves and 32 of Standard's it has only a rough value and no full rollout.

## Limits

- **Races with the cube:** x2 values a cube it owns in a race somewhat too highly. The cost per match is small.
- **No money play.** At 1-1, where only the win counts, x1 is the engine made for it.
- Matches longer than 5 points can be asked for, up to 9, but were not tested.
- A gammon in a race is judged by the network, not by exact tables.

## How it decides

1. [Network](tavlx2/network.py): six chances for every position, from single win to backgammon loss.
2. [Values](tavlx2/prices.py): the chance to win the match for every state of the cube. The [chances at each score](tavlx2/data/match-chances.json) come from x2's own games.
3. [Search](tavlx2/player.py): Standard looks up to two rolls beyond the move. Strong keeps more moves and looks three rolls ahead when the best are close. Cube decisions are searched one roll ahead, and three when they are close.

No scores, games, weights or match tables of another program were used in training. Open Sage and GNU Backgammon served only as opponents and judges.

## Tests

For a Light-only build use `python -m unittest discover -s tests -p test_light.py -v`. For table builds use the following commands.

```sh
python -m unittest discover -s tests -v
COUNT=100 DEVICE=cuda python -m unittest discover -s tests -v
```

They compare x2 with stored decisions of the engine that played the matches. A different move passes only if it is worth the same. The decisions need the full race tables, and are skipped with the compact ones.

[License](../LICENSE): TavlZero Attribution License 1.0. The legal-move generator in x1 is from PureTD by Alex Strehl, under the MIT license. x2 uses no PureTD network.
