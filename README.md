# Compaloc

A C++ register allocator based on graph coloring heuristics and exact backtracking. Developed for the Design of Algorithms course ([L.EIC016](https://sigarra.up.pt/feup/pt/ucurr_geral.ficha_uc_view?pv_ocorrencia_id=484424)).

---

## Features

* **Interference Graph Modeling:** Efficient graph representation using logical soft-deletion (`active` flags) to avoid pointer invalidation during simplification.
* **Allocation Strategies:**
  * **Basic (`basic`):** Pure greedy Kempe simplification and coloring.
  * **Spilling (`spilling, K`):** Evicts up to $K$ high-interference webs to memory.
  * **Splitting (`splitting, K`):** Splits up to $K$ webs across lifetime gaps ($gap > 1$) to reduce interference.
  * **Hybrid (`free`):** Combines Kempe simplification, exact backtracking for hard subgraphs ($\le 20$ nodes), and split-before-spill heuristics.
* **Dual Interface:** Interactive CLI menu and headless batch mode for automated grading.

## Credits

| Name | Github |
| :--- | :--- |
| **Daniel Lobo** | [dcl09](https://github.com/dcl09) |
| **Rodrigo Marques** | [Rodrigo-Marques-UP](https://github.com/Rodrigo-Marques-UP)|
| **Contributor** | |

