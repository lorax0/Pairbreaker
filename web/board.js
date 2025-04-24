const COLUMNS = "ABCDEFGHJKLMNOPQRST";
function starLines(size) {
  const edge = size >= 13 ? 3 : 2;
  return [edge, Math.floor(size / 2), size - 1 - edge];
}

export class BoardView {
  constructor(canvas, { onPick, isLegal }) {
    this.canvas = canvas;
    this.ctx = canvas.getContext("2d");
    this.onPick = onPick;
    this.isLegal = isLegal;
    this.state = null;
    this.size = 19;
    this.hover = null;
    this.interactive = true;

    canvas.addEventListener("mousemove", (e) => this.#setHover(this.#pointAt(e)));
    canvas.addEventListener("mouseleave", () => this.#setHover(null));
    canvas.addEventListener("click", (e) => {
      const point = this.#pointAt(e);
      if (point) this.onPick(point);
    });
    new ResizeObserver(() => this.#resize()).observe(canvas);
    this.#resize();
  }

  render(state) {
    this.state = state;
    this.size = state.size;
    this.#draw();
  }

  setInteractive(value) {
    this.interactive = value;
    this.canvas.classList.toggle("busy", !value);
    this.#draw();
  }

  #resize() {
    const ratio = window.devicePixelRatio || 1;
    const size = Math.round(this.canvas.clientWidth * ratio);
    if (size > 0 && this.canvas.width !== size) {
      this.canvas.width = size;
      this.canvas.height = size;
      this.#draw();
    }
  }

  get #cell() {
    return this.canvas.width / (this.size + 1.3);
  }

  #pos(x, y) {
    const cell = this.#cell;
    const margin = cell * 1.15;
    return [margin + x * cell, margin + (this.size - 1 - y) * cell];
  }

  #pointAt(event) {
    const rect = this.canvas.getBoundingClientRect();
    const scale = this.canvas.width / rect.width;
    const cell = this.#cell;
    const margin = cell * 1.15;
    const x = Math.round(((event.clientX - rect.left) * scale - margin) / cell);
    const y = this.size - 1 - Math.round(((event.clientY - rect.top) * scale - margin) / cell);
    return x >= 0 && x < this.size && y >= 0 && y < this.size ? { x, y } : null;
  }

  #setHover(point) {
    const same = point && this.hover && point.x === this.hover.x && point.y === this.hover.y;
    if (same || (!point && !this.hover)) return;
    this.hover = point;
    this.#draw();
  }

  #draw() {
    const { ctx, canvas } = this;
    const cell = this.#cell;
    const w = canvas.width;

    const wood = ctx.createLinearGradient(0, 0, w, w);
    wood.addColorStop(0, "#e6c07f");
    wood.addColorStop(0.5, "#ddb26c");
    wood.addColorStop(1, "#d3a35b");
    ctx.fillStyle = wood;
    ctx.fillRect(0, 0, w, w);
    this.#grain(w);

    ctx.strokeStyle = "rgba(60, 38, 14, 0.75)";
    ctx.lineWidth = Math.max(1, cell * 0.035);
    for (let i = 0; i < this.size; i++) {
      const [x0, y0] = this.#pos(i, 0);
      const [x1, y1] = this.#pos(i, this.size - 1);
      this.#line(x0, y0, x1, y1);
      const [a0, b0] = this.#pos(0, i);
      const [a1, b1] = this.#pos(this.size - 1, i);
      this.#line(a0, b0, a1, b1);
    }

    ctx.fillStyle = "rgba(60, 38, 14, 0.85)";
    for (const sx of starLines(this.size)) {
      for (const sy of starLines(this.size)) {
        const [x, y] = this.#pos(sx, sy);
        ctx.beginPath();
        ctx.arc(x, y, cell * 0.11, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    ctx.fillStyle = "rgba(60, 38, 14, 0.8)";
    ctx.font = `600 ${Math.round(cell * 0.36)}px system-ui, sans-serif`;
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    for (let i = 0; i < this.size; i++) {
      const [x] = this.#pos(i, 0);
      ctx.fillText(COLUMNS[i], x, cell * 0.45);
      ctx.fillText(COLUMNS[i], x, w - cell * 0.4);
      const [, y] = this.#pos(0, i);
      ctx.fillText(String(i + 1), cell * 0.45, y);
      ctx.fillText(String(i + 1), w - cell * 0.42, y);
    }

    const state = this.state;
    if (!state) return;

    for (const p of state.captured ?? []) {
      const [x, y] = this.#pos(p.x, p.y);
      const r = cell * 0.18;
      ctx.strokeStyle = "rgba(170, 40, 20, 0.75)";
      ctx.lineWidth = cell * 0.07;
      this.#line(x - r, y - r, x + r, y + r);
      this.#line(x - r, y + r, x + r, y - r);
    }

    for (let i = 0; i < state.cells.length; i++) {
      const c = state.cells[i];
      if (c === ".") continue;
      this.#stone(i % this.size, Math.floor(i / this.size), c === "b" ? 0 : 1, 1);
    }

    if (state.winningRow?.length) {
      const first = this.#pos(state.winningRow[0].x, state.winningRow[0].y);
      const last = state.winningRow.at(-1);
      const end = this.#pos(last.x, last.y);
      ctx.strokeStyle = "rgba(47, 160, 85, 0.85)";
      ctx.lineCap = "round";
      ctx.lineWidth = cell * 0.18;
      this.#line(first[0], first[1], end[0], end[1]);
      ctx.lineCap = "butt";
    }

    if (state.last) {
      const [x, y] = this.#pos(state.last.x, state.last.y);
      ctx.fillStyle = state.last.player === 0 ? "#f2e6d0" : "#2a2420";
      ctx.beginPath();
      ctx.arc(x, y, cell * 0.12, 0, Math.PI * 2);
      ctx.fill();
    }

    if (state.hint) {
      const [x, y] = this.#pos(state.hint.x, state.hint.y);
      ctx.strokeStyle = "#1f7a3e";
      ctx.lineWidth = cell * 0.08;
      ctx.setLineDash([cell * 0.12, cell * 0.08]);
      ctx.beginPath();
      ctx.arc(x, y, cell * 0.42, 0, Math.PI * 2);
      ctx.stroke();
      ctx.setLineDash([]);
    }

    const h = this.hover;
    if (h && this.interactive && !state.over && this.isLegal(h.x, h.y)) {
      this.#stone(h.x, h.y, state.toMove, 0.45);
    }
  }

  #grain(w) {
    const { ctx } = this;
    ctx.save();
    ctx.globalAlpha = 0.06;
    ctx.strokeStyle = "#5a3a12";
    for (let i = 0; i < 46; i++) {
      const y = (i / 46) * w + Math.sin(i * 12.9) * 6;
      ctx.lineWidth = 1 + (i % 3);
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.bezierCurveTo(w * 0.3, y + Math.sin(i) * 10, w * 0.7, y - Math.cos(i) * 10, w, y + 4);
      ctx.stroke();
    }
    ctx.restore();
  }

  #line(x0, y0, x1, y1) {
    const { ctx } = this;
    ctx.beginPath();
    ctx.moveTo(x0, y0);
    ctx.lineTo(x1, y1);
    ctx.stroke();
  }

  #stone(px, py, player, alpha) {
    const { ctx } = this;
    const cell = this.#cell;
    const [x, y] = this.#pos(px, py);
    const r = cell * 0.46;
    ctx.save();
    ctx.globalAlpha = alpha;
    if (alpha === 1) {
      ctx.shadowColor = "rgba(40, 20, 0, 0.45)";
      ctx.shadowBlur = cell * 0.15;
      ctx.shadowOffsetX = cell * 0.05;
      ctx.shadowOffsetY = cell * 0.07;
    }
    const g = ctx.createRadialGradient(x - r * 0.35, y - r * 0.4, r * 0.1, x, y, r);
    if (player === 0) {
      g.addColorStop(0, "#6a6a6a");
      g.addColorStop(0.55, "#1c1c1c");
      g.addColorStop(1, "#050505");
    } else {
      g.addColorStop(0, "#ffffff");
      g.addColorStop(0.7, "#e9e5dc");
      g.addColorStop(1, "#c8c1b4");
    }
    ctx.fillStyle = g;
    ctx.beginPath();
    ctx.arc(x, y, r, 0, Math.PI * 2);
    ctx.fill();
    ctx.restore();
  }
}
