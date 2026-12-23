const gridEl = document.getElementById("grid");
const statusEl = document.getElementById("status-text");
const timerEl = document.getElementById("timer");
const undoBtn = document.getElementById("btn-undo");
const winBanner = document.getElementById("win-banner");
const winTime = document.getElementById("win-time");

let state = null;
let selected = null;
let seconds = 0;
let timerId = null;

function formatTime(sec) {
  const m = String(Math.floor(sec / 60)).padStart(2, "0");
  const s = String(sec % 60).padStart(2, "0");
  return `${m}:${s}`;
}

function startTimer() {
  stopTimer();
  timerId = setInterval(() => {
    seconds += 1;
    timerEl.textContent = formatTime(seconds);
  }, 1000);
}

function stopTimer() {
  if (timerId) {
    clearInterval(timerId);
    timerId = null;
  }
}

function buildGrid() {
  gridEl.innerHTML = "";
  for (let r = 0; r < 9; r++) {
    for (let c = 0; c < 9; c++) {
      const cell = document.createElement("div");
      cell.className = "cell";
      if (r === 2 || r === 5) cell.classList.add("row-box-end");
      cell.dataset.r = r;
      cell.dataset.c = c;
      cell.addEventListener("click", () => {
        selected = { r, c };
        render(null);
      });
      gridEl.appendChild(cell);
    }
  }
}

function render(animateTarget) {
  if (!state) return;
  const cells = gridEl.children;
  for (let i = 0; i < cells.length; i++) {
    const el = cells[i];
    const r = Number(el.dataset.r);
    const c = Number(el.dataset.c);
    const val = state.board[r][c];
    const isFixed = state.fixed[r][c] === 1;
    const isConflict = state.conflict[r][c] === 1;

    el.textContent = val === 0 ? "" : String(val);
    el.className = "cell";
    if (r === 2 || r === 5) el.classList.add("row-box-end");
    if (isFixed) el.classList.add("fixed");
    else if (val !== 0) el.classList.add("user");

    if (selected) {
      const sameBox =
        Math.floor(selected.r / 3) === Math.floor(r / 3) &&
        Math.floor(selected.c / 3) === Math.floor(c / 3);
      if (selected.r === r && selected.c === c) el.classList.add("selected");
      else if (selected.r === r || selected.c === c || sameBox) el.classList.add("peer");
    }

    if (isConflict) el.classList.add("conflict");

    if (animateTarget && animateTarget.r === r && animateTarget.c === c) {
      void el.offsetWidth;
      el.classList.add(animateTarget.type);
    }
  }

  undoBtn.disabled = !state.canUndo;
  if (state.solved) {
    stopTimer();
    winTime.textContent = `Completed in ${formatTime(seconds)}`;
    winBanner.classList.remove("hidden");
    statusEl.textContent = "Solved!";
  } else if (selected) {
    statusEl.textContent = `Selected R${selected.r + 1}, C${selected.c + 1}`;
  }
}

async function api(path, anim = null) {
  try {
    const res = await fetch(path);
    state = await res.json();
    render(anim);
  } catch (e) {
    statusEl.textContent = "Server not running. Run the C program, then refresh.";
  }
}

document.querySelectorAll(".key").forEach((btn) => {
  btn.addEventListener("click", async () => {
    if (!selected) {
      statusEl.textContent = "Click a cell first.";
      return;
    }
    const v = Number(btn.dataset.val);
    await api(`/api/move?r=${selected.r}&c=${selected.c}&v=${v}`, {
      r: selected.r, c: selected.c, type: "pop"
    });
  });
});

document.getElementById("btn-erase").addEventListener("click", async () => {
  if (!selected) return;
  await api(`/api/erase?r=${selected.r}&c=${selected.c}`);
});

undoBtn.addEventListener("click", async () => {
  await api("/api/undo");
});

document.getElementById("btn-hint").addEventListener("click", async () => {
  await api("/api/hint");
  if (state && state.hint && state.hint.r >= 0) {
    selected = { r: state.hint.r, c: state.hint.c };
    render({ r: state.hint.r, c: state.hint.c, type: "hint-flash" });
  }
});

document.getElementById("btn-restart").addEventListener("click", async () => {
  winBanner.classList.add("hidden");
  seconds = 0;
  timerEl.textContent = "00:00";
  startTimer();
  await api("/api/restart");
});

async function startNewGame() {
  winBanner.classList.add("hidden");
  const level = document.getElementById("difficulty").value;
  seconds = 0;
  timerEl.textContent = "00:00";
  startTimer();
  await api(`/api/new?level=${encodeURIComponent(level)}`);
}

document.getElementById("btn-new").addEventListener("click", startNewGame);
document.getElementById("btn-play-again").addEventListener("click", startNewGame);

// Keyboard: 1-9 to fill, Backspace/Delete to erase, arrows to move
document.addEventListener("keydown", (e) => {
  if (!winBanner.classList.contains("hidden") || e.target.tagName === "SELECT") return;
  const moves = { ArrowUp: [-1, 0], ArrowDown: [1, 0], ArrowLeft: [0, -1], ArrowRight: [0, 1] };
  if (e.key >= "1" && e.key <= "9") {
    document.querySelector(`.key[data-val="${e.key}"]`).click();
  } else if (e.key === "Backspace" || e.key === "Delete") {
    document.getElementById("btn-erase").click();
  } else if (moves[e.key]) {
    e.preventDefault();
    const [dr, dc] = moves[e.key];
    selected = selected
      ? { r: (selected.r + dr + 9) % 9, c: (selected.c + dc + 9) % 9 }
      : { r: 0, c: 0 };
    render(null);
  }
});

buildGrid();
api("/api/state").then(startTimer);
