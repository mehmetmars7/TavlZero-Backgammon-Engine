# Midpoints, worst-case loss and optimality

Suppose a move has an unknown value $q$ in a proved interval $[L,U]$ of win probabilities. Estimating that value and choosing a move from several intervals are different mathematical questions.

## A single estimate

For any real number $c$, the largest possible absolute error is

$$
\max_{q\in[L,U]}|q-c|=\frac{U-L}{2}+
\left|c-\frac{L+U}{2}\right|.
$$

This follows by checking the two endpoints. The unique minimizer is the midpoint. Complementing the interval reverses its endpoints and complements the midpoint, so changing the viewpoint preserves this estimate.

## Several moves

For candidate $i$ write $m_i=(L_i+U_i)/2$ and $r_i=(U_i-L_i)/2$. Let $k$ maximize $m_i$. For every rival $j$,

$$
q_j-q_k\le m_j-m_k+r_j+r_k\le r_j+r_k.
$$

Consequently, if every interval has width at most $\varepsilon$, picking a largest midpoint loses at most $\varepsilon$ in win probability. The inequality can be sharp when equal-midpoint intervals allow opposite endpoints.

For independent interval constraints the sharp worst-case regret of playing $k$ is

$$
R_k=\max\left(0,\max_{j\ne k}(U_j-L_k)\right).
$$

Choose the opponent of the comparison at its upper endpoint and the chosen move at its lower endpoint to attain the bound. For a sole legal move take $R_k=0$.

## Why a separate certificate matters

Consider intervals $[0.59,0.61]$, $[0.51,0.68]$ and $[0.40,0.41]$. The first has the highest midpoint, but the second could still be better by $0.09$. The third is dominated even before any extra calculation. A sufficient certificate is $L_k\ge U_j$ for every other move. When values share constraints, [advantage chains](Closure.md) can certify a stronger comparison.
