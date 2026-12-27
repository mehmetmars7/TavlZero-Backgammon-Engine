# TavlZero

**A one-point backgammon engine**

TavlZero x1 takes a board and a roll, chooses a legal move and estimates the mover’s chance of winning. A single win, a gammon and a backgammon have the same value. There is no doubling cube.

While the checkers can still meet, x1 combines a self-play network with selective search up to five plies. Once the sides have passed each other, a mathematical race solver bounds the winning probability and can sometimes prove which move is best.

[Mathematics](Maths-and-Game-Theory-of-Backgammon/README.md) · [Engine](x1/one_point/) · [Race solver](x1/race/) · [License](LICENSE)

## Play an opening roll

Use 64-bit Linux, Python 3.10 or later, GCC with OpenMP, GNU Make, GMP and OpenSSL. The following commands start in the repository root on Ubuntu.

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

| Tables | Build command | Approximate table size | Use |
|---|---|---:|---|
| Compact | `make -j4 race` | 447 MiB | Start here. The search also handles races with wide bounds. |
| Full | `make -j4 race-full` | 46.8 GiB | Optional upgrade for tighter race evaluation. Allow extra disk space during generation. |

The player selects the full tables when available. A CUDA device is optional. CPU searches at high depth can take considerably longer.

## Analyze a position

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
| `--profile compact` or `--profile full` | Choose an installed race table set. |
| `--json` or `--lines` | Write one JSON record or process a stream of JSON requests. |

The race solver has a separate 95 ms search target. Neither time setting guarantees a wall-clock deadline.

## Python API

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
4. At the fifth ply, use the same [516 weighted triples](x1/one_point/data/balanced.csv) for all candidates. The [dice construction](Maths-and-Game-Theory-of-Backgammon/Dice/Balanced-triples.md) preserves the joint distribution of each pair of rolls and every pattern of doubles. General three-roll interactions remain approximate.
5. In a pure race, use [bounds on the chance of winning](Maths-and-Game-Theory-of-Backgammon/Races/Exact-play.md). When the race solver must choose among unresolved candidates, it uses [interval midpoints](Maths-and-Game-Theory-of-Backgammon/Races/Midpoint.md). A midpoint estimate alone gives no proof of optimality.

## Verification

To check the packaged source files, run `sha256sum -c SHA256SUMS` at the repository root before building. After building, run the tests from `x1/`.

```sh
python -m unittest discover -s tests -p 'test_dice_law.py' -v
make test
```

The first command checks the dice probabilities with integer arithmetic. The complete suite exercises move generation, search and race handling. The reference test for full tables skips itself under the compact profile.

## License and attribution

Copyright © 2026 Mehmet Mars Seven. See the [MIT license](LICENSE) and [citation metadata](CITATION.cff).

The legal-move generator is from PureTD by Alex Strehl. Its [notice](x1/third_party/puretd/NOTICE) and [MIT license](x1/third_party/puretd/LICENSE) accompany the source. TavlZero uses its own [network weights](x1/one_point/data/network.pt).

## Acknowledgments

TavlZero was built in collaboration with OpenAI's GPT-Astra 6.3 and Anthropic's Claude Opus 5.6.
