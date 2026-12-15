# KaczLab

An interactive animation of Bound-Optimized Randomized Kaczmarz (BORK) solving a tall, noisy
system $Ax = b$ ($m$ equations, $n$ unknowns).

The method is from the paper **Bound-Optimized Randomized Kaczmarz for Least-Squares Problems**
(Wyatt Whiting, [arXiv:2612.13652](https://arxiv.org/abs/2612.13652v1)). Each step samples row
$i_k$ with probability $\Vert a_{i_k}\Vert_2^2 / \Vert A\Vert_F^2$ and moves a fraction $\alpha_k$ of
the way to that row's hyperplane, with the step size chosen to minimize a bound on the expected error:

```math
\alpha_k = \frac{\kappa^{-2}\gamma_k}{\kappa^{-2}\gamma_k + 1}, \qquad
x_{k+1} = x_k + \alpha_k \, \frac{b_{i_k} - a_{i_k}^\top x_k}{\Vert a_{i_k}\Vert_2^2} \, a_{i_k}, \qquad
\gamma_{k+1} = \gamma_k \left(1 - \kappa^{-2}\alpha_k\right).
```

- **Domain (left):** where $x$ lives.
- **Codomain (right):** where $Ax$ and $b$ live.
- **Middle:** the system $Ax = b$, with the chosen row highlighted.

The program is native C (raylib + OpenGL), so it draws at the display's refresh rate and can run
for millions of iterations.

## Run it

`kaczlab.run` (about 0.4 MB) is the whole program. It needs:

- 64-bit Intel/AMD Linux with glibc 2.27 or newer (Ubuntu 18.04+, Debian 10+, Fedora 28+,
  RHEL/Rocky 8+);
- a desktop session (X11, or Wayland with XWayland) with OpenGL 3.3.

There is nothing to install.

```
sh kaczlab.run                     # open the window
sh kaczlab.run --case ill --rk     # start on a problem from the menu, with plain RK shown
sh kaczlab.run --install           # add "KaczLab" to the applications menu
sh kaczlab.run --uninstall         # remove the menu entry and the unpacked files
sh kaczlab.run --help              # all options
sh kaczlab.run --save demo.mp4     # render a 30 s 1080p movie instead (needs ffmpeg)
```

The first start unpacks the program into `~/.local/share/kaczlab/`, which takes under a
second.

## Controls

**Bottom bar**

- **Transport:** back 100 / 10 / 1, play, pause.
- **Speed slider:** from 0.25× to 65,536×. At 1× there is one row every 1.5 s.
- **Forward:** 1 / 10 / 100.
- **Jump field + go:** any number of steps, typed as `42000` or `4.2e4` (negative goes back).
  Very large jumps are computed in the background while a progress note shows.
- **reset** restarts the current problem.
- **start $x_0 = 0$ / far** switches between starting from zero and starting very far away.
- **Problem menu** (the ▴ button) picks a test case.
- **new problem** draws a fresh random instance of the same case.
- **Toggles:** RK, TARK, planes (every row's hyperplane at once, around $x^\ast$), graphs, labels and
  auto-rotate.

**Keys**

| Key | Action |
|---|---|
| space | play / pause |
| → / ← | step +1 (staged) / −1 |
| j | type a number of steps to jump (Enter to go) |
| shift + → / ← | ±10 |
| page up / page down | ±100 |
| ↑ / ↓ | speed |
| p | problem menu |
| r | reset |
| n | new problem |
| f | start from 0 or far |
| 1 / 2 | RK / TARK |
| h | all hyperplanes |
| g / l / a | graphs / labels / rotate |
| F11 | fullscreen |
| q | quit |

**Mouse**

- **Scroll** in a sub-plot to zoom it about the cursor.
- **Hold space** with the cursor in a sub-plot and move the mouse to pan it (a quick tap of space
  still plays or pauses). Dragging a 2-D sub-plot also pans it.
- Your zoom and pan stay relative to the automatic view, which keeps following the iterate. A
  small reset icon appears in the corner of a sub-plot you have moved; click it to go back.
- **Drag** a 3-D sub-plot to turn it. The camera moves on a cylinder: sideways turns it about the
  vertical axis, and up/down raises or lowers the eye. The horizontal plane never tilts sideways.
- **Hover** a row of $A$ (or $b$): the other rows turn nearly transparent so that row's whole slab,
  and so its depth, shows. A note gives its norm, sampling probability and residual entry, and its
  hyperplane appears as a ghost in every domain sub-plot, in the row's own colour.

## Problem menu

| Case | What it shows |
|---|---|
| Gaussian rows | the default: unequal row lengths, moderate noise |
| Well-conditioned | singular values bunched together: fast, near-exponential decay |
| Ill-conditioned (slow) | $\sigma_{\max}/\sigma_{\min} = 25$: large $\kappa$, slow convergence |
| A few heavy rows | six rows are 10× longer, hold most of $\Vert A\Vert_F^2$ and are picked most often |
| Nearly parallel rows | hyperplanes meet at shallow angles, so projections zig-zag slowly |
| Nearly consistent | tiny noise: $\alpha_k \approx 1$ (BORK = RK) for a long time, then decays |
| Very noisy | large residual $r^\ast$: $\alpha_k$ drops early and RK stalls high |
| Misspecified parameters | $\kappa = 1.1\,\kappa(A)$ and $\gamma_0 = 10^3\,\gamma^\ast$, as in Fig. 6 of the paper |
| Polynomial fit | Chebyshev basis at equispaced points (paper §2.2, with degree 7) |
| Fourier fit, irregular samples | random sample points, equal row norms (paper §2.4, with degree 3) |
| Two unknowns | the classic Kaczmarz picture in the plane |
| Many unknowns | 40 unknowns; the 18 slowest directions are drawn on each side |

## What is drawn

**Domain and codomain panels.** High-dimensional spaces are cut into 3-D and 2-D panels, each
along its own orthonormal directions.

- Domain directions: the right singular vectors $v_i$.
- Codomain directions: $\hat{r}$ (the direction of the least-squares residual) and the left singular
  vectors $u_i$.
- The red squares sit on the residual $b - Ax_k$. Their total area is $\Vert b - Ax_k\Vert_2^2$. Each codomain
  view keeps its whole square in sight and zooms in as it shrinks.
- **Gridlines** sit at whole multiples of a power of ten, fixed to the coordinates, and are
  labelled subtly in each corner ("grid $10^{-2}$"). The next finer decade fades in only once the
  current lines are more than a view apart.
- **The path of $x_k$** is drawn back to where it last left the view: transparent there, opaque at
  the newest point.

**$Ax = b$ in the middle.**

- $A$ keeps its flat heat-map cells.
- Each row also has depth proportional to $\Vert a_i\Vert_2$, receding up and to the left, so row norms can
  be read off the skyline. Norm-squared sampling picks the deepest rows most often.
- The $x_k$ column turns green entry by entry as each entry comes within $\tau$ of $x^\ast$.

**Plots (styled like the paper's figures).**

- **Error $\Vert x_k - x^\ast\Vert_2^2$:** the dotted line is the bound of Theorem 1.2, $\gamma_k \lambda^2$, where
  $\lambda^2 = \Vert r^\ast\Vert_2^2 / \Vert A\Vert_F^2$ (eq. 5). Also drawn:
  - the RK convergence horizon $\Vert A^\dagger\Vert_2^2 \, \Vert r^\ast\Vert_2^2$ (Theorem 1.1);
  - the critical boundary $K_\epsilon$ for $\epsilon = 1/2$ (eq. 11).
- **Step size $\alpha_k$.**
- **Residual $\Vert b - Ax_k\Vert_2^2$ (right):** drawn in the red of the residual squares, with its floor
  $\Vert r^\ast\Vert_2^2$. Plain RK and TARK are added in their own colours when toggled on.

## Build from source

```
sudo apt install git python3-venv libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev
./build.sh          # -> ./kaczlab
./build.sh run      # also -> ./kaczlab.run
```

`build.sh` does the following:

1. Fetches raylib 5.5.
2. Fetches the zig compiler with pip (unless `zig` is already on PATH).
3. Compiles everything for glibc 2.27, so the binary runs on older distributions too.

The fonts in `assets/fonts/` are embedded in the binary. They are subsets of Latin Modern Math (GUST
Font License) and DejaVu Sans (Bitstream Vera licence); see the licence files there. raylib is
under the zlib licence.
