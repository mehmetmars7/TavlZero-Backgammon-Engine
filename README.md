# TavlZero

**Two backgammon engines: x1 for one-point games, x2 for matches**

| Engine | Made for | Gammons, cube and match score |
|---|---|---|
| [**x1**](x1/one_point/) | One-point games, where any win counts the same | Not used |
| [**x2**](x2/README.md) | Matches: checker plays, doubles, takes and passes. Tested at 5 points | Used |

Both use networks trained by self-play and a selective search while the checkers can still meet. With the table profiles, once the sides have passed each other, a mathematical race solver bounds the winning probability and can sometimes prove which one-point move is best. x2 adds gammons, the doubling cube and the match score, and uses the rules and race solver of x1.

x2 has two versions with the same network. Their cube decisions are the same.

- **Strong** is the default and the version of the final match. It looks up to three rolls ahead when the best moves are close, and is best run on a GPU.
- **Standard** (`--standard`) is quicker. It looks up to two rolls ahead.

[x2](x2/README.md) · [Mathematics](Game-theory-maths/README.md) · [x1 engine](x1/one_point/) · [Race solver](x1/race/) · [License](LICENSE)

## Results

Wins against Open Sage, corrected for the luck of the dice. Above 50% is better than Open Sage.

| Engine | Opponent | Played | Corrected | 95% range | Plain wins |
|---|---|---|---:|---:|---:|
| x1 | Open Sage 4-ply | 1,000 one-point games | **50.69%** | 50.44% to 50.94% | 49.60% |
| x1 | Open Sage 3-ply | 2,000 one-point games | **50.72%** | 50.55% to 50.89% | 52.05% |
| x2 Strong | Open Sage 3-ply | 996 matches to 5 points | **50.54%** | 50.25% to 50.84% | 54.2% |
| x2 Standard | Open Sage 3-ply | 700 matches to 5 points | 50.20% | 49.87% to 50.53% | 51.7% |

The result of Standard is not a proven lead, because its range includes 50%.

On [Open Sage's public 5-point benchmark](https://www.bgsage.ai/botperformance/) the error rate was **0.296** for Strong (0.254 to 0.339) and 0.345 for Standard (0.302 to 0.388). Lower is better. The answers of this benchmark come from Open Sage, which can favour that program. Neither engine has played against eXtreme Gammon, and these results do not show that x2 is stronger than it.

**The reported strength needs the full race tables** (46.8 GiB). The x2 results were measured with the frozen research version, the matches on Linux and the benchmark on macOS. The packaged x2 has been tested on Linux only. See [x2's results and limits](x2/README.md#results).

## Short on disk space?

[Play in a browser](https://mehmetmars7.github.io/tavlzero/) with no installation, or choose **Light** for local x1 and x2. Light uses the browser’s [trained race model](x1/one_point/data/race.npz) (428 KiB) and skips both large table builds. It keeps the regular x1 and x2 networks. The shared native bearoff file still takes 36.4 MiB, in addition to Python, PyTorch and the engine files.

From the repository root on Ubuntu with Python 3.10 or later, use these commands instead of the table installation below.

```sh
sudo apt-get install g++ make python3-venv
cd x1
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
make -j4 light
python -m one_point start 31 --profile light --device cpu --plies 1
(cd ../x2 && python -m tavlx2 --profile light --standard 'XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:5:10')
```

Pass `--profile light` on each invocation, or `Player(profile="light")` in either Python API. Automatic selection still expects installed tables. To test just this installation, run `make test-light` from `x1/` in the active environment.

### How close is Light?

For separated positions, the native engines first check their shared exact bearoff lookup (up to eight home checkers per side). Otherwise Light estimates how many rolls each side needs to finish. It builds small one-sided distributions in memory for home boards or at most four checkers, and uses the neural model for other layouts. The player on roll wins if the two sides need the same number of rolls. The model learned from the full race solver. Its estimates cannot certify an optimal move.

On the 400 stored x2 race positions, the mean absolute difference in game-winning probability between Light and Full was **0.042 percentage points** and the maximum was **1.46 percentage points**. These are differences in position estimates. Match strength with Light has not been measured. Use Full to reproduce the reported benchmark setup. With both profiles installed, reproduce this comparison from `x2/` using `python compare_races.py`.

## Play an opening roll with x1

This also builds what x2 needs. Use 64-bit Linux, Python 3.10 or later, GCC with OpenMP, GNU Make, GMP and OpenSSL. The following commands start in the repository root on Ubuntu.

```sh
sudo apt-get install g++ make libgmp-dev libssl-dev python3-venv
cd x1
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
make -j4 race
make -j4
python -m one_point start 31 --device cpu --plies 1
```

For the opening 3–1, `8/5 6/5` means moving one checker from point 8 and one from point 6 to make the 5-point. The last command uses a single ply for a quick installation check. Run `python -m one_point start 31` for the default search.

Run the remaining commands from `x1/` with the virtual environment active. The build generates the race tables locally and checks their digests. The network weights ship with the source.

| Profile | Build command in `x1/` | Race data on disk, excluding the shared bearoff file | Use |
|---|---|---:|---|
| Light | `make -j4 light` | 428 KiB | Neural estimates for limited storage. Select explicitly. |
| Compact | `make -j4 race && make -j4` | 447 MiB | The search also handles races with wide bounds. |
| Full | `make -j4 race-full && make -j4` | 46.8 GiB | Tighter race evaluation, needed for the reported strength. Allow extra disk space during generation. |

Both engines select the full tables when available. A CUDA device is optional. CPU searches at high depth can take considerably longer.

## Ask x2 in a match

After the build above, with the virtual environment active:

```sh
(cd ../x2 && python -m tavlx2 --standard 'XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:5:10')
```

Without `--standard` the Strong version answers. [x2's guide](x2/README.md) covers cube decisions, options and Python.

## Analyze a one-point position with x1

```sh
python -m one_point 'XGID=-b----E-C---eE---c-e----B-:0:0:1:31:0:0:0:1:10'
python -m one_point --json -- '-b----E-C---eE---c-e----B-' 64
printf '%s\n' '{"position":"start","dice":"31"}' | python -m one_point --lines --plies 1
```

The XGID turn field sets the player on roll. A bare 26-character board assumes White to move, with uppercase checkers moving from point 24 toward point 1. Score and cube fields have no effect. Use `--lines` to keep a single process open for a sequence of positions.

| Option | Meaning |
|---|---|
| `--plies N` | Maximum depth from 1 to 5. The default is 5. |
| `--ms N` | Soft contact search budget in milliseconds. Defaults to 5,000 on CUDA and 30,000 on CPU. Use 0 for unlimited search. |
| `--device cpu` or `--device cuda` | Choose the network device explicitly. |
| `--profile light`, `compact` or `full` | Choose the small race model or an installed table set. |
| `--json` or `--lines` | Write one JSON record or process a stream of JSON requests. |

The race solver has a separate 95 ms search target. Neither time setting guarantees a wall-clock deadline.

## Python API of x1

```python
from one_point import START, Player

with Player() as player:
    move = player.play(START, (3, 1))
    print(move.text, move.win, move.plies)
    next_board = move.board
```

`move.win` is the estimated probability for the player who made the move. The board already has the opponent on roll. A true `move.proved` means no legal move can be better under perfect play. A true `move.stopped` means the clock interrupted the search. Use one caller per player and keep the context manager open across moves.

## How x1 chooses

1. [Generate legal moves](x1/one_point/board.py). Resolve forced plays and consult the [two-checker bounds](x1/one_point/small.py) where applicable.
2. [Score positions](x1/one_point/network.py) with a network trained from random initialization by self-play. Its targets include the engine’s own three-ply evaluations, bearoff values and race bounds.
3. [Search competing moves](x1/one_point/search.py). Keep the leading twelve and protect the best move that ends contact. Deeper stages concentrate on closer alternatives.
4. At the fifth ply, use the same [516 weighted triples](x1/one_point/data/balanced.csv) for all candidates. The [dice construction](Game-theory-maths/Dice/Balanced-triples.md) preserves the joint distribution of each pair of rolls and every pattern of doubles. General three-roll interactions remain approximate.
5. With Light, search race moves using the model above. With tables, use [bounds on the chance of winning](Game-theory-maths/Races/Exact-play.md). When the race solver must choose among unresolved candidates, it uses [interval midpoints](Game-theory-maths/Races/Midpoint.md). A midpoint estimate alone gives no proof of optimality.

## Verification

To check the packaged source files, run `sha256sum -c SHA256SUMS` at the repository root before building. After building, run the tests of x1 from `x1/`.

```sh
python -m unittest discover -s tests -p 'test_dice_law.py' -v
make test
```

The first command checks the dice probabilities with integer arithmetic. The complete suite exercises move generation, search and race handling. The reference test for full tables skips itself under the compact profile. The [tests of x2](x2/README.md#tests) run from `x2/`.

## License and attribution

Copyright © 2026 Mehmet Mars Seven. The [TavlZero Attribution License 1.0](LICENSE) permits commercial use, including in closed-source software.

If you distribute software incorporating any part of TavlZero or offer a service using it, credit the project and author in a place users can readily find. Include the license with distributions. For published research, see the [citation metadata](CITATION.cff).

> Uses [TavlZero](https://github.com/mehmetmars7/TavlZero-Backgammon-Engine) by Mehmet Mars Seven

The legal-move generator is from PureTD by Alex Strehl. Its [notice](x1/third_party/puretd/NOTICE) and [MIT license](x1/third_party/puretd/LICENSE) accompany the source. TavlZero uses its own network weights, for [x1](x1/one_point/data/network.pt) and for [x2](x2/tavlx2/data/network.pt).

## Acknowledgments

TavlZero was built in collaboration with OpenAI's GPT-Astra 6.3 and Anthropic's Claude Opus 5.6.
