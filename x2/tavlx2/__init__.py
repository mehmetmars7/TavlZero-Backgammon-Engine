"""TavlZero x2: full backgammon in matches, with gammons and the doubling cube.

Boards, legal moves, network inputs and race tables come from x1 in the folder beside this one.
"""
import os
from pathlib import Path
import sys

sys.path.insert(0, os.environ.get('TAVLZERO_X1', str(Path(__file__).resolve().parents[2]/'x1')))
from one_point.board import START, describe, from_xg, to_xg  # noqa: E402,F401
from .player import Cube, Move, Player  # noqa: E402,F401
