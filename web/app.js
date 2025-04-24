import createPairbreaker from "./pairbreaker.js";
import { BoardView } from "./board.js";

const SEAT_NAMES = ["Human", "Easy bot", "Medium bot", "Hard bot"];
const LEVELS = ["easy", "medium", "hard"];
const COLUMNS = "ABCDEFGHJKLMNOPQRST";
const STATS_KEY = "pairbreaker-stats";
const HARD_THINK_MS = 1500;
const HINT_THINK_MS = 800;
const MIN_BOT_DELAY_MS = 350;

const $ = (id) => document.getElementById(id);
const status = $("status");
const setup = $("setup");

const pairbreaker = await createPairbreaker();
const worker = new Worker(new URL("./worker.js", import.meta.url), { type: "module" });

let game = null;
let seats = [0, 2];
let request = 0;
let hint = null;
let message = null;
let recorded = false;

const board = new BoardView($("board"), {
  onPick: (point) => humanMove(point),
  isLegal: (x, y) => game?.isLegal(x, y) ?? false,
});

function humanTurn() {
  return !game.outcome() && seats[game.toMove()] === 0;
}

function seatsFromSetup() {
  const form = new FormData(setup);
  const opponent = Number(form.get("opponent"));
  const side = Number(form.get("side"));
  return side === 0 ? [0, opponent] : [opponent, 0];
}

function newGame() {
  cancelRequest();
  game?.delete();
  game = new pairbreaker.Game(
    setup.elements.tournament.checked,
    setup.elements.variant.value === "keryo",
    Number(setup.elements.size.value),
  );
  seats = seatsFromSetup();
  recorded = false;
  hint = null;
  message = null;
  update();
  nextTurn();
}

function humanMove(point) {
  if (request || !humanTurn()) return;
  const error = game.play(point.x, point.y);
  if (error) {
    message = { text: capitalize(error) + ".", kind: "error" };
    update();
    return;
  }
  hint = null;
  message = null;
  update();
  nextTurn();
}

function nextTurn() {
  if (game.outcome() || seats[game.toMove()] === 0) return;
  const level = seats[game.toMove()] - 1;
  ask("move", level, level === 2 ? HARD_THINK_MS : 0);
}

function ask(kind, level, milliseconds) {
  request += 1;
  const id = request;
  worker.postMessage({
    id,
    kind,
    level,
    milliseconds,
    seed: Math.floor(Math.random() * 2 ** 32) + 1,
    save: game.save(seats[0], seats[1]),
  });
  board.setInteractive(false);
  update();
}

worker.onmessage = ({ data }) => {
  if (data.id !== request) return;
  const wait = Math.max(0, MIN_BOT_DELAY_MS - data.elapsed);
  const apply = () => {
    if (data.id !== request) return;
    request = 0;
    board.setInteractive(true);
    if (data.error) {
      message = { text: data.error, kind: "error" };
    } else if (data.kind === "hint") {
      hint = data.move;
      message = { text: `Try ${data.move.name}.` };
    } else {
      game.play(data.move.x, data.move.y);
      hint = null;
      message = null;
    }
    update();
    nextTurn();
  };
  data.kind === "hint" ? apply() : setTimeout(apply, wait);
};

function cancelRequest() {
  request = 0;
  board.setInteractive(true);
}

function undo() {
  cancelRequest();
  if (!game.history().length) return;
  const humans = seats.filter((s) => s === 0).length;
  do {
    game.undo();
  } while (humans > 0 && game.history().length && seats[game.toMove()] !== 0);
  hint = null;
  message = { text: "Move taken back." };
  update();
  nextTurn();
}

function showHint() {
  if (request || !humanTurn()) return;
  ask("hint", 2, HINT_THINK_MS);
}

function save() {
  const blob = new Blob([game.save(seats[0], seats[1])], { type: "text/plain" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = "pairbreaker-save.txt";
  link.click();
  URL.revokeObjectURL(link.href);
}

async function load(file) {
  const text = await file.text();
  const loaded = game.load(text);
  if (loaded.error) {
    message = { text: `Cannot load ${file.name}: ${loaded.error}.`, kind: "error" };
    update();
    return;
  }
  cancelRequest();
  seats = [loaded.black, loaded.white];
  setup.elements.tournament.checked = game.tournament();
  setup.elements.variant.value = game.keryo() ? "keryo" : "classic";
  setup.elements.size.value = String(game.size());
  recorded = false;
  const humanSide = seats[0] === 0 ? 0 : 1;
  setup.elements.side.value = String(humanSide);
  setup.elements.opponent.value = String(seats[1 - humanSide]);
  hint = null;
  message = { text: `Loaded ${file.name}.` };
  update();
  nextTurn();
}

function update() {
  const history = game.history();
  const last = history.at(-1);
  const outcome = game.outcome();
  const winner = game.winner();

  board.render({
    size: game.size(),
    cells: game.cells(),
    toMove: game.toMove(),
    last: last ? { x: last.x, y: last.y, player: last.player } : null,
    captured: last?.captured ?? [],
    winningRow: game.winningRow(),
    hint,
    over: outcome !== 0,
  });

  const humans = seats.filter((s) => s === 0).length;
  for (const player of [0, 1]) {
    const card = $(`player-${player}`);
    card.classList.toggle("active", !outcome && game.toMove() === player);
    card.classList.toggle("winner", winner === player);
    $(`seat-${player}`).textContent =
      seats[player] === 0 ? (humans === 2 ? `Player ${player + 1}` : "You") : SEAT_NAMES[seats[player]];
    const taken = game.captures(player);
    const goal = game.capturesToWin();
    $(`captures-${player}`).textContent = `${taken}/${goal}`;
    $(`capbar-${player}`).style.width = `${(100 * taken) / goal}%`;
    $(`captured-${player}`).title = `${taken} of ${goal} stones captured`;
  }

  const list = $("moves");
  list.replaceChildren(
    ...history.map((move) => {
      const item = document.createElement("li");
      item.textContent = move.name;
      if (move.captured.length) {
        const cap = document.createElement("span");
        cap.className = "cap";
        cap.textContent = ` ×${move.captured.length}`;
        cap.title = "captured " + move.captured.map((p) => p.name).join(" ");
        item.append(cap);
      }
      return item;
    }),
  );
  list.scrollTop = list.scrollHeight;

  status.className = "status";
  if (outcome) {
    const name = winner === 0 ? "Black" : "White";
    const human = winner >= 0 && seats[winner] === 0 && humans === 1;
    const who = human ? "You win" : `${name} wins`;
    status.textContent =
      outcome === 1 ? `${who} with five in a row.` : outcome === 2 ? `${who} by captures.` : "Draw.";
    status.classList.add("win");
  } else if (message) {
    status.textContent = message.text;
    if (message.kind) status.classList.add(message.kind);
  } else if (request) {
    status.textContent = `${SEAT_NAMES[seats[game.toMove()]]} is thinking…`;
  } else {
    const name = game.toMove() === 0 ? "Black" : "White";
    const center = Math.floor(game.size() / 2);
    const centerName = `${COLUMNS[center]}${center + 1}`;
    const opening = history.length === 0 && game.tournament() ? ` The first stone goes on ${centerName}.` : "";
    const second =
      history.length === 2 && game.tournament() ? " Keep at least three points from the centre." : "";
    status.textContent = `${humans === 1 ? "Your move" : `${name} to move`}.${opening}${second}`;
  }

  if (outcome && !recorded) {
    recordResult(winner);
  }
  renderStats();

  $("undo").disabled = history.length === 0 || humans === 0;
  $("hint").disabled = !humanTurn() || Boolean(request);
}

function readStats() {
  try {
    return JSON.parse(localStorage.getItem(STATS_KEY)) ?? {};
  } catch {
    return {};
  }
}

function recordResult(winner) {
  recorded = true;
  const humanSide = seats.indexOf(0);
  const botSeat = seats[1 - humanSide];
  if (humanSide < 0 || botSeat === 0) return;
  const stats = readStats();
  const level = LEVELS[botSeat - 1];
  const entry = stats[level] ?? { won: 0, lost: 0, drawn: 0 };
  if (winner < 0) entry.drawn += 1;
  else if (winner === humanSide) entry.won += 1;
  else entry.lost += 1;
  stats[level] = entry;
  localStorage.setItem(STATS_KEY, JSON.stringify(stats));
}

function renderStats() {
  const stats = readStats();
  $("stats").replaceChildren(
    ...LEVELS.map((level) => {
      const entry = stats[level] ?? { won: 0, lost: 0, drawn: 0 };
      const row = document.createElement("tr");
      for (const value of [`${level[0].toUpperCase()}${level.slice(1)} bot`, entry.won, entry.lost, entry.drawn]) {
        const cell = document.createElement("td");
        cell.textContent = value;
        row.append(cell);
      }
      return row;
    }),
  );
}

function capitalize(text) {
  return text.charAt(0).toUpperCase() + text.slice(1);
}

$("new").addEventListener("click", newGame);
$("undo").addEventListener("click", undo);
$("hint").addEventListener("click", showHint);
$("save").addEventListener("click", save);
$("load").addEventListener("change", (e) => {
  const file = e.target.files[0];
  if (file) load(file);
  e.target.value = "";
});
setup.addEventListener("change", newGame);
$("reset-stats").addEventListener("click", () => {
  localStorage.removeItem(STATS_KEY);
  renderStats();
});

$("move-form").addEventListener("submit", (e) => {
  e.preventDefault();
  const input = $("move-input");
  const text = input.value.trim().toUpperCase();
  const column = COLUMNS.slice(0, game.size()).indexOf(text[0]);
  const row = Number(text.slice(1));
  if (!text || column < 0 || !Number.isInteger(row) || row < 1 || row > game.size()) {
    message = { text: `"${input.value}" is not a point. Use a column letter and a row, like K10.`, kind: "error" };
    update();
    return;
  }
  input.value = "";
  humanMove({ x: column, y: row - 1 });
});

newGame();
