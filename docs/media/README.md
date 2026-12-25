# README media

Images used by the root `README.md`. To replace one, keep the file name and
overwrite it.

| File | Content | Size |
|---|---|---|
| `visualizer.png` | Visualizer tab, `maze1` (100 x 80) after an A\* run: 245 cells visited, 160-step path | 1600 x 1000 |
| `compare.png` | Compare tab, `maze1` after all four algorithms finish, with badges, summary, bar chart and legend | 1600 x 1000 |
| `desktop.png` | SFML desktop app, `maze1` after a Dijkstra run (stats in the title bar) | window size |
| `demo.gif` | About 13 s on a generated Large maze (81 x 49, seed 185, loops 10%): A\* in the Visualizer, then the four-way race in the Compare view, where DFS visits the fewest cells but takes a 204-step path against the shortest 168 | 900 px wide, under 5 MB |

How they were made:

- **Web captures:** `pathd` plus the Vite dev server, driven by headless Edge
  over the Chrome DevTools Protocol at a 1600 x 1000 viewport and device scale
  factor 1. Stills use `Page.captureScreenshot`.
- **GIF:** frames come from `Page.startScreencast`. Pillow resamples them to
  12.5 fps by timestamp, scales them to 900 px wide and quantizes them against
  one shared 256-colour palette with the theme colours pinned and no dithering.
  Identical consecutive frames are merged, and pixels unchanged since the
  previous frame are written as transparent, so each frame stores only what
  moved. The recorder pins the maze by adding `"seed": 185` to the app's
  `/api/maze/generate` request through the DevTools `Fetch` domain.
- **Desktop:** `PathfindingVisualizer.exe 100 80 --maze mazes/maze1.txt`,
  with the L, Up and D keys posted to the window, captured with
  `PrintWindow(PW_RENDERFULLCONTENT)`.

Keep the GIF under about 5-8 MB so it loads quickly on GitHub. For a longer or
sharper recording, upload an MP4 by dragging it into a GitHub issue or the web
editor, and put the `https://github.com/user-attachments/assets/...` URL in the
README on its own line instead of committing the video.
