# TreeViz

A desktop app (Qt Widgets, C++17) that animates search trees and heaps step
by step. It shows every comparison, rotation, split and swap, follows each
operation in its pseudocode, and lets the trees race each other on the same
keys.

![An AVL tree rotating after an insert, with the pseudocode drawer open](docs/images/single-view.png)

## Features

- Five trees: binary search tree, AVL tree, red-black tree, B-tree and binary heap
- Insert, remove and search any key from 1 to 99, or insert a random one
- Extract the minimum from the heap, whose array is drawn below the tree
- In-order, pre-order, post-order and level-order traversals for every tree
- Nodes slide to their new places: rotations, splits, merges and swaps are easy to follow
- Build a tree from random, ascending, descending or zig-zag keys, at once or key by key
- Switch the tree type at any time: the same keys morph into the new shape
- Play, pause, single step and restart, with adjustable speed
- Live counts of comparisons, rotations (or swaps, splits and merges), height and keys
- Pseudocode drawer that follows the running operation line by line
- **Race:** two trees side by side, doing the same operations
- **Compare all:** every tree at once, with a live scoreboard, ranked at the end
- Runs on Qt 5.15 and Qt 6, on Linux with X11 or Wayland

## Trees

| Tree | How it stays fast |
|---|---|
| **Binary Search Tree** | It doesn't: sorted keys turn it into a long list |
| **AVL Tree** | Rotates whenever one subtree gets two levels taller than the other |
| **Red-Black Tree** | Colors nodes red or black, and recolors or rotates so no path is more than twice as long as another |
| **B-Tree (2-3-4)** | Nodes hold 1 to 3 keys; full nodes split, so every leaf stays at the same depth |
| **Binary Heap** | Not a search tree: every parent is smaller than its children, so the minimum is always at the root. Always complete, stored as an array |

## Build and run

Requires CMake and Qt 5.15 or Qt 6 (Widgets); tested with Qt 5.15 and Qt 6.4.
CMake uses Qt 6 when it is installed, otherwise Qt 5. On Ubuntu / Pop!_OS,
install one of:

```bash
sudo apt install cmake g++ qt6-base-dev
```

```bash
sudo apt install cmake g++ qtbase5-dev
```

Then build and run:

```bash
cmake -S . -B build/Release -DCMAKE_BUILD_TYPE=Release
cmake --build build/Release -j
./build/Release/TreeViz
```

Or open `CMakeLists.txt` in Qt Creator.

On a Wayland desktop the Qt 5 build runs through XWayland, which avoids
harmless but noisy Qt warnings. Use `./build/Release/TreeViz -platform wayland`
to run natively.

## Using it

### Building a tree

Pick the **order** of the keys and **how many** (7, 15, 31 or 63) in the
toolbar: a new tree is built right away, and **Build** makes another one with
new keys. Sorted keys show why balancing matters: they turn the binary search
tree into a list. Tick **Animate** to watch the keys go in one after another.
**Clear** removes every node.

Pick a tree in the sidebar to see the same keys, inserted in the same order,
in that kind of tree.

### Operations

Type a key and press **Insert**, **Remove** or **Search** (Return inserts).
**Insert a random key** picks one that isn't in the tree yet, and **Extract the
minimum** removes the heap's root. The search trees ignore duplicate keys; the
heap keeps them.

| Control | What it does |
|---|---|
| **Play** / **Pause** | Continue or stop the operation; once it has finished, Play shows it again |
| **Step** | Show exactly one step |
| **Restart** | Replay the latest operation from its start |
| **Speed** | Animation speed, from 0.5 to 60 steps per second |

**Height** counts levels: a lone root has height 1, and an empty tree 0.
Some textbooks count edges instead, which gives one less. It is the most
comparisons a search can need in the three binary search trees.

Blue rings mark the nodes compared on the way, the yellow ring the node the
latest step worked on, and a green ring the node a search found. In the AVL
tree the number by each node is its balance factor, red when it is out of
balance. The status bar explains every step, then sums up the operation.

### Traversals

**In-order**, **Pre-order**, **Post-order** and **Level-order** visit every
node and collect the keys below the tree, newest highlighted. In-order lists
the keys of a search tree in sorted order. A B-tree visits all keys of a node
at once, except in-order, which visits them between its children.

### Pseudocode

The **Pseudocode** tab on the right edge slides a drawer over the tree; the
tree moves aside, so no nodes are hidden. It highlights the line the latest
step executed; use **Step** or a low speed to follow along.

![A binary heap moving a key down after extracting the minimum](docs/images/heap.png)

### Race and Compare all

**Race** shows two trees side by side, each picked from its lane's dropdown.
**Compare all** runs all five at once, next to a live scoreboard. Click the
button again to return to the single view. The toolbar controls apply to
every lane, and the lanes run 10 times faster than the single view.

![Compare all after inserting 31 ascending keys: every tree ranked by comparisons](docs/images/compare-all.png)

Every lane starts empty and works through the same keys: the keys on screen,
in the order they were inserted. **Workload** chooses what it does with them:

- **Insert the keys**
- **Insert, then search each**
- **Insert, then remove each**

One shared clock gives every lane the same number of steps per frame. When
all lanes are done they are ranked, and the status bar shows the result.
**Winner by** chooses the ranking, lower is better: **Comparisons** (all key
comparisons, the default) or **Height** (the greatest height reached). Every
tree counts a comparison each time it compares the key with another one, the
way its pseudocode does.
Changing it re-ranks a finished race. Badges show how far behind each lane
is, e.g. `+56%`.

## Tests

```bash
ctest --test-dir build/Release --output-on-failure
```

Runs hundreds of random inserts, removes, searches and extractions on every
tree, against `std::multiset`. Every recorded step must be a well-formed tree
in search order (heaps: a complete tree), with a valid pseudocode line. After
each operation the tests check the AVL balance and heights, the red-black
rules, the B-tree's key counts and equal leaf depths, and heap order. Also
checks every traversal against an independent version, the heights for
sorted keys, that building matches inserting, empty trees and missing keys,
and the key orders that Build uses.

## Project layout

| Path | Contents |
|---|---|
| `trees/` | `Tree` base class, one class per tree, and `TreeRegistry` |
| `inputs.*` | The keys Build uses: random, ascending, descending or zig-zag |
| `treeview.*` | Tree layout, drawing, animation and playback |
| `raceview.*` | Race and Compare all lanes, shared race clock, scoreboard and ranking |
| `codeview.*`, `codedrawer.*` | Pseudocode panel and its sliding drawer |
| `mainwindow.*` | Toolbar, sidebar and switching between views |
| `tests/` | Qt Test suite run by ctest |
| `docs/images/` | Screenshots used in this README |

## Adding a tree

1. Subclass `Tree` (`trees/tree.h`), or `SearchTree` for a binary search tree
   with its own balancing. Implement `insertKey()`, `removeKey()`,
   `searchKey()` and `pseudocode()`. Change the nodes in `t` and call
   `record()` after every step worth showing, with the pseudocode line it
   executed, the node it worked on and a short note. Count work in
   `comparisons` and `restructures`. Binary trees use `left` and `right`;
   trees with several keys per node set `t.multiway` and use `keys` and
   `children`.
2. Register it with a key and display name in `trees/treeregistry.cpp`, e.g.
   `entry<AvlTree>("AVL", "AVL Tree")`, and add the files to `CORE_SOURCES` in
   `CMakeLists.txt`. The sidebar, both race views and most tests pick it up
   automatically.
3. Add its key to the list in the `registry` test (`tests/tst_trees.cpp`), and
   a tooltip for its sidebar button to `tips` in `mainwindow.cpp`.

## License

TreeViz is free software, licensed under the
[GNU General Public License v3.0](LICENSE). You may use, change and share it;
if you distribute a program based on it, that program must also be released
under the GPLv3 with its source code.
