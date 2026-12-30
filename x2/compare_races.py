"""Compare Light and Full win estimates on the stored x2 race positions."""
from pathlib import Path

import numpy as np

from tavlx2 import Player


def win(profile, boards):
    net = Player(profile=profile, device='cpu').prices.network
    return net.chances(boards)[:, :3].sum(axis=1)


if __name__ == '__main__':
    with np.load(Path(__file__).parent/'tests/decisions.npz') as data:
        boards = data['race_board'].astype(np.int32)
    difference = 100 * np.abs(win('light', boards) - win('full', boards))
    print(f'{len(boards)} races, absolute difference in percentage points')
    print(f'Mean {difference.mean():.4f}, maximum {difference.max():.4f}')
