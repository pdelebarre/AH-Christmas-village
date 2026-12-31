# 3D models

Two interactive 3D models show how to build the electronics. Each has 24 steps. In every step the new parts light up, and a table lists the exact holes and wires.

| Model | Use it for |
|---|---|
| [`breadboard-guide.html`](breadboard-guide.html) | From the first upload to a working test build, the 20 lamps and the installation |
| [`solder-board-guide.html`](solder-board-guide.html) | The final board, from the top and from the underside, with a test after each stage |

| Breadboard | Solder board |
|---|---|
| ![Breadboard](images/breadboard.png) | ![Solder board](images/solder-board-top.png) |

## Open a model

GitHub shows only the source of an HTML file, so download it first:

1. Open the file on GitHub and choose **Download raw file**.
2. Open the downloaded file in a browser. You need an internet connection, because the 3D library (three.js) loads from the web.

To open both models from a link instead, switch on GitHub Pages for this repository, with the `main` branch and the `/docs` folder.

## Use a model

- Drag to turn. Pinch or scroll to zoom.
- **Previous** and **Next step** move through the build. The browser remembers your step.
- Solder board only: **Top side** and **Underside** turn the board over. Amber points are the ones to solder now. Silver points are done.

The models show positions and wiring. They are not print files, and there is no 3D-printed case yet. In the breadboard model, the microSD module is drawn the other way round from the one used here: follow the names printed on your module.

## How the models are made

Each model is one HTML file, drawn with three.js r128. There is no build step: change the file and reload the page. One unit in the model is one hole distance, 2.54 mm.

| In the code | What it does |
|---|---|
| `STEPS` | The text, table and camera position of each step |
| `ROW`, `X(c)`, `H(row, column)` | Breadboard: turns a hole such as `a14` into a 3D position |
| `ZZ`, `PR(r)`, `P('14A')` | Solder board: the same |
| `SOCK` | Solder board: first hole, row and pin names of each socket |
| `WIRES` | Solder board: step, from, to, colour, corner points and height of each wire |
| `part(first, last)` | A group of shapes that is visible from one step to another |
| `d1()`, `tlc()`, `amp()`, `sdm()` | The modules. The solder board uses its own versions: `myD1()`, `myTLC()`, `myAmp()`, `mySD()` |

### Example: move a wire on the solder board

1. Find the wire in `WIRES`, for example `["am2", "7J", "14J", "blue", [], 0.6]`.
2. Change the holes. For a wire with corners, also change the `[row, z]` points.
3. Change the same holes in the table and text of step `am2` in `STEPS`.
4. Reload the page and look at that step from both sides.
5. Change the wire table in the [build instructions](../build-instructions.md#5-build-the-solder-board) too.
