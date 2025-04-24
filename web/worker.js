import createPairbreaker from "./pairbreaker.js";

const ready = createPairbreaker();

self.onmessage = async ({ data }) => {
  const pairbreaker = await ready;
  const game = new pairbreaker.Game(true, false, 19);
  try {
    const loaded = game.load(data.save);
    if (loaded.error) {
      self.postMessage({ id: data.id, error: loaded.error });
      return;
    }
    const started = performance.now();
    const result = game.suggest(data.level, data.milliseconds, data.seed);
    self.postMessage({
      id: data.id,
      kind: data.kind,
      move: { x: result.x, y: result.y, name: result.name },
      depth: result.depth,
      nodes: result.nodes,
      winning: result.winning,
      losing: result.losing,
      elapsed: performance.now() - started,
    });
  } finally {
    game.delete();
  }
};
