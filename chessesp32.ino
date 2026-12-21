#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// ===================== CONFIGURATION =====================
const char* AP_SSID     = "Chess32";
const char* AP_PASS     = "test1234";

const int BUTTON_PIN    = 0;     // Built-in BOOT button (active LOW)
const int LED_PIN       = 2;     // Built-in LED (Solid = Standby, Slow Blink = Active)
const int MAX_PLAYERS   = 2;     // Strictly 2 players (WHITE & BLACK)

const unsigned long BLINK_INTERVAL = 800;
const unsigned long DEBOUNCE_DELAY = 50;

// ===================== SERVER OBJECTS =====================
WebServer server(80);
WebSocketsServer webSocket(81);

// ===================== STATE VARIABLES =====================
bool serverActive = false;
bool ledState = HIGH;
unsigned long lastBlinkTime = 0;

int lastButtonReading = HIGH;
int buttonState = HIGH;
unsigned long lastDebounceTime = 0;

struct PlayerSlot {
  bool active;
  uint8_t clientId;
  String color; // "w" or "b"
};

PlayerSlot players[MAX_PLAYERS];
String latestGameState = ""; // Stores latest synced board JSON for reconnects

// ===================== WEB UI (RABBIT R1 / TEENAGE ENGINEERING CHESS) =====================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
<title>CHESS32 // R1</title>
<style>
  :root {
    --bg: #0b0b0b;
    --chassis: #151515;
    --screen: #0a0a0a;
    --border: #2a2a2a;
    --orange: #ff4d00;
    --orange-hi: #ff6e2e;
    --white-piece: #f5f5ef;
    --sq-light: #242424;
    --sq-dark: #161616;
    --text: #f3f3ee;
    --muted: #7b7b75;
    --green: #00e676;
    --red: #ff2e2e;
  }

  * {
    box-sizing: border-box;
    -webkit-tap-highlight-color: transparent;
    user-select: none;
    -webkit-user-select: none;
  }

  body {
    margin: 0;
    min-height: 100vh;
    background-color: var(--bg);
    background-image: radial-gradient(#232323 1px, transparent 1px);
    background-size: 16px 16px;
    color: var(--text);
    font-family: ui-monospace, "SF Mono", "JetBrains Mono", Menlo, Consolas, monospace;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 12px;
  }

  .device {
    width: 100%;
    max-width: 420px;
    background: var(--chassis);
    border: 2px solid var(--border);
    border-radius: 26px;
    padding: 16px;
    box-shadow: 0 24px 60px rgba(0, 0, 0, 0.75), inset 0 1px 0 rgba(255, 255, 255, 0.06);
    position: relative;
    overflow: hidden;
  }

  /* Top Hardware Bar */
  .topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 12px;
  }

  .brand {
    display: flex;
    align-items: center;
    gap: 8px;
  }

  .badge {
    background: var(--orange);
    color: #0b0b0b;
    font-weight: 900;
    font-size: 12px;
    letter-spacing: 1px;
    padding: 4px 8px;
    border-radius: 6px;
  }

  .sub {
    font-size: 10px;
    color: var(--muted);
    letter-spacing: 1px;
  }

  .pill {
    display: flex;
    align-items: center;
    gap: 6px;
    background: #101010;
    border: 1px solid var(--border);
    padding: 4px 10px;
    border-radius: 999px;
    font-size: 10px;
    letter-spacing: 0.8px;
  }

  .dot {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: var(--muted);
  }
  .dot.on  { background: var(--green); box-shadow: 0 0 8px var(--green); }
  .dot.tx  { background: var(--orange); box-shadow: 0 0 8px var(--orange); }
  .dot.off { background: var(--red); box-shadow: 0 0 8px var(--red); }

  /* OLED Telemetry Strip */
  .oled {
    background: var(--screen);
    border: 1.5px solid #262626;
    border-radius: 14px;
    padding: 11px 13px;
    margin-bottom: 12px;
    box-shadow: inset 0 4px 12px rgba(0, 0, 0, 0.85);
  }

  .oled-top {
    display: flex;
    justify-content: space-between;
    align-items: center;
    font-size: 10px;
    color: var(--muted);
    margin-bottom: 6px;
  }

  .status-line {
    display: flex;
    justify-content: space-between;
    align-items: center;
  }

  .turn-text {
    font-size: 15px;
    font-weight: 800;
    letter-spacing: 1.2px;
    transition: color 0.2s;
  }

  .turn-text.my-turn { color: var(--green); }
  .turn-text.opp-turn { color: var(--orange); }
  .turn-text.check { color: var(--red); animation: blinkCheck 0.8s infinite; }

  @keyframes blinkCheck {
    0%, 100% { opacity: 1; }
    50% { opacity: 0.45; }
  }

  .role-tag {
    font-size: 10px;
    font-weight: 800;
    padding: 3px 8px;
    border-radius: 6px;
    border: 1px solid #333;
    letter-spacing: 1px;
  }
  .role-tag.white { background: #222; color: var(--white-piece); }
  .role-tag.black { background: rgba(255,77,0,0.16); color: var(--orange); border-color: var(--orange); }

  /* Captured Row */
  .cap-row {
    display: flex;
    justify-content: space-between;
    align-items: center;
    min-height: 20px;
    margin: 6px 2px;
    font-size: 14px;
    letter-spacing: 1px;
  }

  .cap-label {
    font-size: 9px;
    color: var(--muted);
    letter-spacing: 1px;
  }

  .cap-pieces-w { color: var(--white-piece); }
  .cap-pieces-b { color: var(--orange); }

  /* Recessed Chess Board */
  .board-frame {
    background: #0d0d0d;
    border: 1.5px solid #2a2a2a;
    border-radius: 16px;
    padding: 8px;
    position: relative;
    box-shadow: inset 0 4px 16px rgba(0, 0, 0, 0.9);
  }

  .board {
    display: grid;
    grid-template-columns: repeat(8, 1fr);
    aspect-ratio: 1 / 1;
    width: 100%;
    border-radius: 10px;
    overflow: hidden;
    position: relative;
  }

  .sq {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    cursor: pointer;
    transition: background-color 0.16s ease;
  }

  .sq.light { background: var(--sq-light); }
  .sq.dark  { background: var(--sq-dark); }

  .sq.last-move {
    box-shadow: inset 0 0 0 2px rgba(255, 77, 0, 0.45);
    background: rgba(255, 77, 0, 0.14);
  }

  .sq.selected {
    background: rgba(255, 77, 0, 0.32) !important;
    box-shadow: inset 0 0 0 2px var(--orange);
  }

  .sq.in-check {
    background: rgba(255, 46, 46, 0.35) !important;
    box-shadow: inset 0 0 12px var(--red);
  }

  /* Move Hints */
  .sq.hint::after {
    content: "";
    width: 26%;
    height: 26%;
    border-radius: 50%;
    background: var(--orange);
    opacity: 0.85;
    animation: popIn 0.16s ease;
  }

  .sq.capture-hint::after {
    content: "";
    position: absolute;
    inset: 4px;
    border-radius: 50%;
    border: 2.5px solid var(--orange);
    opacity: 0.9;
    animation: popIn 0.16s ease;
  }

  @keyframes popIn {
    0% { transform: scale(0.3); opacity: 0; }
    100% { transform: scale(1); opacity: 0.9; }
  }

  /* Coordinates */
  .coord {
    position: absolute;
    font-size: 8px;
    font-weight: 700;
    color: rgba(255, 255, 255, 0.22);
    pointer-events: none;
  }
  .coord.rank { top: 2px; left: 3px; }
  .coord.file { bottom: 1px; right: 3px; }

  /* Pieces */
  .piece {
    font-size: clamp(24px, 7.2vw, 34px);
    line-height: 1;
    pointer-events: none;
    transition: transform 0.15s cubic-bezier(0.22, 1, 0.36, 1);
    z-index: 2;
  }

  .piece.w {
    color: var(--white-piece);
    text-shadow: 0 2px 6px rgba(0, 0, 0, 0.85);
  }

  .piece.b {
    color: var(--orange);
    text-shadow: 0 2px 8px rgba(255, 77, 0, 0.35), 0 1px 2px rgba(0, 0, 0, 0.9);
  }

  .sq.selected .piece {
    transform: scale(1.14) translateY(-2px);
  }

  /* Floating Animation Layer */
  .anim-piece {
    position: fixed;
    z-index: 50;
    pointer-events: none;
    font-size: clamp(24px, 7.2vw, 34px);
    line-height: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    transition: transform 0.22s cubic-bezier(0.2, 0.9, 0.3, 1);
  }
  .anim-piece.w { color: var(--white-piece); text-shadow: 0 6px 14px rgba(0,0,0,0.9); }
  .anim-piece.b { color: var(--orange); text-shadow: 0 6px 14px rgba(255,77,0,0.5); }

  /* Hardware Controls Footer */
  .controls {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 10px;
    margin-top: 14px;
  }

  .hw-btn {
    border: none;
    border-radius: 12px;
    padding: 12px 10px;
    font-family: inherit;
    font-size: 11px;
    font-weight: 800;
    letter-spacing: 1.2px;
    cursor: pointer;
    transition: transform 0.07s, box-shadow 0.07s;
  }

  .hw-btn.primary {
    background: linear-gradient(180deg, var(--orange-hi) 0%, var(--orange) 100%);
    color: #0b0b0b;
    box-shadow: 0 5px 0 #9e3000;
  }
  .hw-btn.primary:active {
    transform: translateY(4px);
    box-shadow: 0 1px 0 #9e3000;
  }

  .hw-btn.secondary {
    background: #222;
    color: var(--text);
    border: 1px solid #353535;
    box-shadow: 0 5px 0 #111;
  }
  .hw-btn.secondary:active {
    transform: translateY(4px);
    box-shadow: 0 1px 0 #111;
  }

  /* Overlays (Room Full / Disconnected / Promotion) */
  .overlay {
    position: absolute;
    inset: 0;
    background: rgba(11, 11, 11, 0.95);
    display: none;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    text-align: center;
    padding: 26px;
    z-index: 30;
  }
  .overlay.show { display: flex; }

  .ov-code {
    background: var(--orange);
    color: #0b0b0b;
    font-size: 10px;
    font-weight: 900;
    letter-spacing: 1.5px;
    padding: 4px 10px;
    border-radius: 6px;
    margin-bottom: 12px;
  }

  .overlay h2 {
    margin: 0 0 8px;
    font-size: 20px;
    letter-spacing: 1.5px;
  }

  .overlay p {
    margin: 0 0 18px;
    font-size: 12px;
    color: var(--muted);
    line-height: 1.5;
  }

  .promo-grid {
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    gap: 10px;
    width: 100%;
    max-width: 280px;
  }

  .promo-btn {
    background: #1d1d1d;
    border: 1.5px solid #353535;
    border-radius: 12px;
    padding: 14px 0;
    font-size: 32px;
    cursor: pointer;
    transition: border-color 0.15s, transform 0.1s;
  }
  .promo-btn:hover { border-color: var(--orange); transform: translateY(-2px); }
</style>
</head>
<body>
  <div class="device">
    <div class="topbar">
      <div class="brand">
        <span class="badge">CHESS32</span>
        <span class="sub">192.168.4.1</span>
      </div>
      <div class="pill">
        <span id="statusDot" class="dot"></span>
        <span id="statusText">LINKING</span>
      </div>
    </div>

    <div class="oled">
      <div class="oled-top">
        <span id="roomCount">PLAYERS: 0 / 2</span>
        <span id="moveCounter">MOVE 0</span>
      </div>
      <div class="status-line">
        <span id="turnText" class="turn-text">WAITING FOR MATCH</span>
        <span id="roleTag" class="role-tag">---</span>
      </div>
    </div>

    <div class="cap-row">
      <span class="cap-label">OPPONENT</span>
      <span id="topCaps"></span>
    </div>

    <div class="board-frame">
      <div id="board" class="board"></div>
    </div>

    <div class="cap-row">
      <span class="cap-label">YOU</span>
      <span id="botCaps"></span>
    </div>

    <div class="controls">
      <button id="resetBtn" class="hw-btn primary">NEW MATCH</button>
      <button id="soundBtn" class="hw-btn secondary">SFX: ON</button>
    </div>

    <!-- Promotion Picker -->
    <div id="promoOverlay" class="overlay">
      <div class="ov-code">PROMOTION</div>
      <h2>SELECT PIECE</h2>
      <div id="promoGrid" class="promo-grid"></div>
    </div>

    <!-- Status / Error Overlay -->
    <div id="overlay" class="overlay">
      <div id="ovCode" class="ov-code">ERR // 00</div>
      <h2 id="ovTitle">DISCONNECTED</h2>
      <p id="ovDesc">Chess32 server is offline.</p>
      <button class="hw-btn secondary" style="width:160px" onclick="location.reload()">RECONNECT</button>
    </div>
  </div>

<script>
  // Unicode Chess Glyphs
  const GLYPHS = {
    wK: "♔", wQ: "♕", wR: "♖", wB: "♗", wN: "♘", wP: "♙",
    bK: "♚", bQ: "♛", bR: "♜", bB: "♝", bN: "♞", bP: "♟"
  };

  let ws = null;
  let myColor = ""; // "w" or "b"
  let playersConnected = 0;
  let isFull = false;
  let soundOn = true;
  let audioCtx = null;

  // Game State
  let board = [];
  let turn = "w";
  let castling = { wK: true, wQ: true, bK: true, bQ: true };
  let epTarget = null; // {r, c} or null
  let lastMove = null; // {fr, fc, tr, tc}
  let captured = { w: [], b: [] }; // pieces captured BY w and BY b
  let moveCount = 0;
  let gameOver = ""; // "", "CHECKMATE", "STALEMATE"
  let winner = "";

  // Selection UI
  let selected = null;
  let legalMoves = [];
  let pendingPromo = null;

  // DOM
  const boardEl = document.getElementById("board");
  const statusDot = document.getElementById("statusDot");
  const statusText = document.getElementById("statusText");
  const roomCount = document.getElementById("roomCount");
  const moveCounter = document.getElementById("moveCounter");
  const turnText = document.getElementById("turnText");
  const roleTag = document.getElementById("roleTag");
  const topCaps = document.getElementById("topCaps");
  const botCaps = document.getElementById("botCaps");
  const overlay = document.getElementById("overlay");
  const ovCode = document.getElementById("ovCode");
  const ovTitle = document.getElementById("ovTitle");
  const ovDesc = document.getElementById("ovDesc");
  const promoOverlay = document.getElementById("promoOverlay");
  const promoGrid = document.getElementById("promoGrid");

  // ===================== SYNTH SFX (TEENAGE ENGINEERING STYLE) =====================
  function playTone(freq, dur, type = "triangle", vol = 0.08) {
    if (!soundOn) return;
    try {
      if (!audioCtx) audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      if (audioCtx.state === "suspended") audioCtx.resume();
      const osc = audioCtx.createOscillator();
      const gain = audioCtx.createGain();
      osc.type = type;
      osc.frequency.setValueAtTime(freq, audioCtx.currentTime);
      gain.gain.setValueAtTime(vol, audioCtx.currentTime);
      gain.gain.exponentialRampToValueAtTime(0.001, audioCtx.currentTime + dur);
      osc.connect(gain);
      gain.connect(audioCtx.destination);
      osc.start();
      osc.stop(audioCtx.currentTime + dur);
    } catch (e) {}
  }

  function sfxMove(isCap, isCheck) {
    if (isCheck) {
      playTone(660, 0.08, "square", 0.06);
      setTimeout(() => playTone(880, 0.12, "square", 0.06), 70);
    } else if (isCap) {
      playTone(260, 0.09, "sawtooth", 0.08);
      setTimeout(() => playTone(160, 0.08, "triangle", 0.07), 50);
    } else {
      playTone(420, 0.05, "triangle", 0.07);
    }
  }

  // ===================== CHESS ENGINE =====================
  function initBoardState() {
    board = [
      ["bR","bN","bB","bQ","bK","bB","bN","bR"],
      ["bP","bP","bP","bP","bP","bP","bP","bP"],
      ["","","","","","","",""],
      ["","","","","","","",""],
      ["","","","","","","",""],
      ["","","","","","","",""],
      ["wP","wP","wP","wP","wP","wP","wP","wP"],
      ["wR","wN","wB","wQ","wK","wB","wN","wR"]
    ];
    turn = "w";
    castling = { wK: true, wQ: true, bK: true, bQ: true };
    epTarget = null;
    lastMove = null;
    captured = { w: [], b: [] };
    moveCount = 0;
    gameOver = "";
    winner = "";
    selected = null;
    legalMoves = [];
  }

  const inBounds = (r, c) => r >= 0 && r < 8 && c >= 0 && c < 8;
  const cloneBoard = (b) => b.map(row => row.slice());

  function findKing(b, color) {
    const target = color + "K";
    for (let r = 0; r < 8; r++)
      for (let c = 0; c < 8; c++)
        if (b[r][c] === target) return { r, c };
    return null;
  }

  function isSquareAttacked(b, r, c, byColor) {
    // Pawns
    const pDir = byColor === "w" ? 1 : -1;
    for (const dc of [-1, 1]) {
      const pr = r + pDir, pc = c + dc;
      if (inBounds(pr, pc) && b[pr][pc] === byColor + "P") return true;
    }
    // Knights
    const kMoves = [[-2,-1],[-2,1],[-1,-2],[-1,2],[1,-2],[1,2],[2,-1],[2,1]];
    for (const [dr, dc] of kMoves) {
      const nr = r + dr, nc = c + dc;
      if (inBounds(nr, nc) && b[nr][nc] === byColor + "N") return true;
    }
    // King
    for (let dr = -1; dr <= 1; dr++) {
      for (let dc = -1; dc <= 1; dc++) {
        if (!dr && !dc) continue;
        const nr = r + dr, nc = c + dc;
        if (inBounds(nr, nc) && b[nr][nc] === byColor + "K") return true;
      }
    }
    // Rooks / Queens (orthogonal)
    for (const [dr, dc] of [[1,0],[-1,0],[0,1],[0,-1]]) {
      let nr = r + dr, nc = c + dc;
      while (inBounds(nr, nc)) {
        const p = b[nr][nc];
        if (p) {
          if (p === byColor + "R" || p === byColor + "Q") return true;
          break;
        }
        nr += dr; nc += dc;
      }
    }
    // Bishops / Queens (diagonal)
    for (const [dr, dc] of [[1,1],[1,-1],[-1,1],[-1,-1]]) {
      let nr = r + dr, nc = c + dc;
      while (inBounds(nr, nc)) {
        const p = b[nr][nc];
        if (p) {
          if (p === byColor + "B" || p === byColor + "Q") return true;
          break;
        }
        nr += dr; nc += dc;
      }
    }
    return false;
  }

  function isInCheck(b, color) {
    const k = findKing(b, color);
    if (!k) return false;
    return isSquareAttacked(b, k.r, k.c, color === "w" ? "b" : "w");
  }

  function getPseudoMoves(b, r, c, cast, ep) {
    const p = b[r][c];
    if (!p) return [];
    const color = p[0], type = p[1];
    const enemy = color === "w" ? "b" : "w";
    const moves = [];

    if (type === "P") {
      const dir = color === "w" ? -1 : 1;
      const startRow = color === "w" ? 6 : 1;
      if (inBounds(r + dir, c) && !b[r + dir][c]) {
        moves.push({ r: r + dir, c });
        if (r === startRow && !b[r + 2 * dir][c]) {
          moves.push({ r: r + 2 * dir, c, dbl: true });
        }
      }
      for (const dc of [-1, 1]) {
        const nr = r + dir, nc = c + dc;
        if (!inBounds(nr, nc)) continue;
        if (b[nr][nc] && b[nr][nc][0] === enemy) {
          moves.push({ r: nr, c: nc, cap: true });
        } else if (ep && ep.r === nr && ep.c === nc) {
          moves.push({ r: nr, c: nc, cap: true, ep: true });
        }
      }
    } else if (type === "N") {
      for (const [dr, dc] of [[-2,-1],[-2,1],[-1,-2],[-1,2],[1,-2],[1,2],[2,-1],[2,1]]) {
        const nr = r + dr, nc = c + dc;
        if (inBounds(nr, nc) && (!b[nr][nc] || b[nr][nc][0] === enemy)) {
          moves.push({ r: nr, c: nc, cap: !!b[nr][nc] });
        }
      }
    } else if (type === "B" || type === "R" || type === "Q") {
      const dirs = [];
      if (type !== "B") dirs.push([1,0],[-1,0],[0,1],[0,-1]);
      if (type !== "R") dirs.push([1,1],[1,-1],[-1,1],[-1,-1]);
      for (const [dr, dc] of dirs) {
        let nr = r + dr, nc = c + dc;
        while (inBounds(nr, nc)) {
          if (!b[nr][nc]) {
            moves.push({ r: nr, c: nc });
          } else {
            if (b[nr][nc][0] === enemy) moves.push({ r: nr, c: nc, cap: true });
            break;
          }
          nr += dr; nc += dc;
        }
      }
    } else if (type === "K") {
      for (let dr = -1; dr <= 1; dr++) {
        for (let dc = -1; dc <= 1; dc++) {
          if (!dr && !dc) continue;
          const nr = r + dr, nc = c + dc;
          if (inBounds(nr, nc) && (!b[nr][nc] || b[nr][nc][0] === enemy)) {
            moves.push({ r: nr, c: nc, cap: !!b[nr][nc] });
          }
        }
      }
      // Castling
      const row = color === "w" ? 7 : 0;
      if (r === row && c === 4 && !isSquareAttacked(b, row, 4, enemy)) {
        if (cast[color + "K"] && !b[row][5] && !b[row][6] &&
            !isSquareAttacked(b, row, 5, enemy) && !isSquareAttacked(b, row, 6, enemy)) {
          moves.push({ r: row, c: 6, castle: "K" });
        }
        if (cast[color + "Q"] && !b[row][3] && !b[row][2] && !b[row][1] &&
            !isSquareAttacked(b, row, 3, enemy) && !isSquareAttacked(b, row, 2, enemy)) {
          moves.push({ r: row, c: 2, castle: "Q" });
        }
      }
    }
    return moves;
  }

  function applyMoveToBoard(b, fr, fc, m, promo = "Q") {
    const nb = cloneBoard(b);
    const p = nb[fr][fc];
    const color = p[0];
    nb[fr][fc] = "";
    if (m.ep) nb[fr][m.c] = "";
    if (m.castle === "K") { nb[fr][5] = nb[fr][7]; nb[fr][7] = ""; }
    if (m.castle === "Q") { nb[fr][3] = nb[fr][0]; nb[fr][0] = ""; }
    if (p[1] === "P" && (m.r === 0 || m.r === 7)) {
      nb[m.r][m.c] = color + promo;
    } else {
      nb[m.r][m.c] = p;
    }
    return nb;
  }

  function getLegalMoves(r, c) {
    const p = board[r][c];
    if (!p) return [];
    const color = p[0];
    return getPseudoMoves(board, r, c, castling, epTarget).filter(m => {
      const nb = applyMoveToBoard(board, r, c, m);
      return !isInCheck(nb, color);
    });
  }

  function hasAnyLegalMove(color) {
    for (let r = 0; r < 8; r++) {
      for (let c = 0; c < 8; c++) {
        if (board[r][c] && board[r][c][0] === color) {
          if (getLegalMoves(r, c).length > 0) return true;
        }
      }
    }
    return false;
  }

  // ===================== ANIMATION & EXECUTION =====================
  function animatePieceGlide(fr, fc, tr, tc, pieceCode, onDone) {
    const fromEl = document.querySelector(`.sq[data-r="${fr}"][data-c="${fc}"]`);
    const toEl = document.querySelector(`.sq[data-r="${tr}"][data-c="${tc}"]`);
    if (!fromEl || !toEl) { onDone(); return; }

    const fromRect = fromEl.getBoundingClientRect();
    const toRect = toEl.getBoundingClientRect();
    const fromPiece = fromEl.querySelector(".piece");
    if (fromPiece) fromPiece.style.opacity = "0";

    const floater = document.createElement("div");
    floater.className = `anim-piece ${pieceCode[0]}`;
    floater.textContent = GLYPHS[pieceCode];
    floater.style.left = fromRect.left + "px";
    floater.style.top = fromRect.top + "px";
    floater.style.width = fromRect.width + "px";
    floater.style.height = fromRect.height + "px";
    document.body.appendChild(floater);

    requestAnimationFrame(() => {
      const dx = toRect.left - fromRect.left;
      const dy = toRect.top - fromRect.top;
      floater.style.transform = `translate(${dx}px, ${dy}px) scale(1.08)`;
    });

    setTimeout(() => {
      floater.remove();
      onDone();
    }, 220);
  }

  function executeMove(fr, fc, tr, tc, promo = "Q", sendToServer = true) {
    const p = board[fr][fc];
    if (!p) return;
    const color = p[0];
    const moves = getLegalMoves(fr, fc);
    const m = moves.find(x => x.r === tr && x.c === tc);
    if (!m) return;

    const capturedPiece = m.ep ? board[fr][tc] : board[tr][tc];
    if (capturedPiece) captured[color].push(capturedPiece);

    const nextBoard = applyMoveToBoard(board, fr, fc, m, promo);

    // Update castling rights
    if (p === "wK") { castling.wK = false; castling.wQ = false; }
    if (p === "bK") { castling.bK = false; castling.bQ = false; }
    if (fr === 7 && fc === 7) castling.wK = false;
    if (fr === 7 && fc === 0) castling.wQ = false;
    if (fr === 0 && fc === 7) castling.bK = false;
    if (fr === 0 && fc === 0) castling.bQ = false;
    if (tr === 7 && tc === 7) castling.wK = false;
    if (tr === 7 && tc === 0) castling.wQ = false;
    if (tr === 0 && tc === 7) castling.bK = false;
    if (tr === 0 && tc === 0) castling.bQ = false;

    epTarget = m.dbl ? { r: (fr + tr) / 2, c: fc } : null;
    lastMove = { fr, fc, tr, tc };
    selected = null;
    legalMoves = [];
    moveCount++;

    animatePieceGlide(fr, fc, tr, tc, p, () => {
      board = nextBoard;
      turn = color === "w" ? "b" : "w";

      const checkNow = isInCheck(board, turn);
      if (!hasAnyLegalMove(turn)) {
        gameOver = checkNow ? "CHECKMATE" : "STALEMATE";
        winner = checkNow ? color : "";
      }

      sfxMove(!!capturedPiece, checkNow);
      render();

      if (sendToServer && ws && ws.readyState === WebSocket.OPEN) {
        ws.send(JSON.stringify({
          type: "move",
          fr, fc, tr, tc, promo,
          state: exportState()
        }));
      }
    });
  }

  function exportState() {
    return { board, turn, castling, epTarget, lastMove, captured, moveCount, gameOver, winner };
  }

  function importState(s) {
    board = s.board;
    turn = s.turn;
    castling = s.castling;
    epTarget = s.epTarget;
    lastMove = s.lastMove;
    captured = s.captured;
    moveCount = s.moveCount;
    gameOver = s.gameOver;
    winner = s.winner;
    selected = null;
    legalMoves = [];
    render();
  }

  // ===================== UI RENDERING =====================
  function render() {
    boardEl.innerHTML = "";
    const flipped = myColor === "b";
    const checkColor = isInCheck(board, turn) ? turn : "";
    const files = ["a","b","c","d","e","f","g","h"];

    for (let vr = 0; vr < 8; vr++) {
      for (let vc = 0; vc < 8; vc++) {
        const r = flipped ? 7 - vr : vr;
        const c = flipped ? 7 - vc : vc;

        const sq = document.createElement("div");
        sq.className = "sq " + ((r + c) % 2 === 0 ? "light" : "dark");
        sq.dataset.r = r;
        sq.dataset.c = c;

        if (lastMove && ((lastMove.fr === r && lastMove.fc === c) || (lastMove.tr === r && lastMove.tc === c))) {
          sq.classList.add("last-move");
        }
        if (selected && selected.r === r && selected.c === c) {
          sq.classList.add("selected");
        }
        const hint = legalMoves.find(m => m.r === r && m.c === c);
        if (hint) {
          sq.classList.add(hint.cap ? "capture-hint" : "hint");
        }

        const p = board[r][c];
        if (p && p === checkColor + "K") {
          sq.classList.add("in-check");
        }

        if (vc === 0) {
          const rk = document.createElement("span");
          rk.className = "coord rank";
          rk.textContent = 8 - r;
          sq.appendChild(rk);
        }
        if (vr === 7) {
          const fl = document.createElement("span");
          fl.className = "coord file";
          fl.textContent = files[c];
          sq.appendChild(fl);
        }

        if (p) {
          const sp = document.createElement("span");
          sp.className = "piece " + p[0];
          sp.textContent = GLYPHS[p];
          sq.appendChild(sp);
        }

        sq.addEventListener("click", () => handleSquareClick(r, c));
        boardEl.appendChild(sq);
      }
    }

    // Telemetry updates
    roomCount.textContent = `PLAYERS: ${playersConnected} / 2`;
    moveCounter.textContent = `MOVE ${moveCount}`;

    if (myColor === "w") {
      roleTag.textContent = "WHITE";
      roleTag.className = "role-tag white";
    } else if (myColor === "b") {
      roleTag.textContent = "ORANGE";
      roleTag.className = "role-tag black";
    }

    // Captured strips
    const myCaps = myColor === "b" ? captured.b : captured.w;
    const oppCaps = myColor === "b" ? captured.w : captured.b;
    botCaps.innerHTML = myCaps.map(p => `<span class="cap-pieces-${p[0]}">${GLYPHS[p]}</span>`).join("");
    topCaps.innerHTML = oppCaps.map(p => `<span class="cap-pieces-${p[0]}">${GLYPHS[p]}</span>`).join("");

    // Turn status
    turnText.className = "turn-text";
    if (playersConnected < 2) {
      turnText.textContent = "WAITING FOR P2...";
      turnText.classList.add("opp-turn");
    } else if (gameOver === "CHECKMATE") {
      turnText.textContent = winner === myColor ? "YOU WIN // MATE" : "CHECKMATE";
      turnText.classList.add(winner === myColor ? "my-turn" : "check");
    } else if (gameOver === "STALEMATE") {
      turnText.textContent = "DRAW // STALEMATE";
    } else if (checkColor) {
      turnText.textContent = turn === myColor ? "CHECK! YOUR TURN" : "OPPONENT IN CHECK";
      turnText.classList.add("check");
    } else if (turn === myColor) {
      turnText.textContent = "YOUR TURN";
      turnText.classList.add("my-turn");
    } else {
      turnText.textContent = "OPPONENT TURN";
      turnText.classList.add("opp-turn");
    }
  }

  function handleSquareClick(r, c) {
    if (gameOver || playersConnected < 2 || turn !== myColor) return;

    const p = board[r][c];
    if (selected) {
      const move = legalMoves.find(m => m.r === r && m.c === c);
      if (move) {
        const movingPiece = board[selected.r][selected.c];
        if (movingPiece[1] === "P" && (r === 0 || r === 7)) {
          showPromotion(selected.r, selected.c, r, c);
        } else {
          executeMove(selected.r, selected.c, r, c, "Q", true);
        }
        return;
      }
    }

    if (p && p[0] === myColor) {
      selected = { r, c };
      legalMoves = getLegalMoves(r, c);
      playTone(540, 0.03, "sine", 0.04);
      render();
    } else {
      selected = null;
      legalMoves = [];
      render();
    }
  }

  function showPromotion(fr, fc, tr, tc) {
    pendingPromo = { fr, fc, tr, tc };
    promoGrid.innerHTML = "";
    ["Q", "R", "B", "N"].forEach(type => {
      const btn = document.createElement("button");
      btn.className = "promo-btn";
      btn.style.color = myColor === "w" ? "var(--white-piece)" : "var(--orange)";
      btn.textContent = GLYPHS[myColor + type];
      btn.onclick = () => {
        promoOverlay.classList.remove("show");
        const { fr, fc, tr, tc } = pendingPromo;
        pendingPromo = null;
        executeMove(fr, fc, tr, tc, type, true);
      };
      promoGrid.appendChild(btn);
    });
    promoOverlay.classList.add("show");
  }

  function showOverlay(code, title, desc) {
    ovCode.textContent = code;
    ovTitle.textContent = title;
    ovDesc.textContent = desc;
    overlay.classList.add("show");
  }

  // ===================== WEBSOCKET CONNECTION =====================
  function connectWS() {
    ws = new WebSocket(`ws://${location.hostname}:81/`);

    ws.onopen = () => {
      statusDot.className = "dot on";
      statusText.textContent = "LINKED";
    };

    ws.onmessage = (evt) => {
      const msg = JSON.parse(evt.data);

      if (msg.type === "full") {
        isFull = true;
        showOverlay("ROOM // FULL", "MATCH IN PROGRESS", "Chess32 supports 2 players at a time. Wait for a slot to open.");
        ws.close();
      } else if (msg.type === "welcome") {
        myColor = msg.color;
        playersConnected = msg.players;
        if (msg.state) {
          importState(msg.state);
        } else {
          initBoardState();
          render();
        }
      } else if (msg.type === "players") {
        playersConnected = msg.count;
        statusDot.className = playersConnected === 2 ? "dot on" : "dot tx";
        statusText.textContent = playersConnected === 2 ? "LIVE" : "WAIT P2";
        render();
      } else if (msg.type === "move") {
        executeMove(msg.fr, msg.fc, msg.tr, msg.tc, msg.promo || "Q", false);
      } else if (msg.type === "reset") {
        initBoardState();
        playTone(720, 0.08, "triangle", 0.06);
        render();
      }
    };

    ws.onclose = () => {
      statusDot.className = "dot off";
      statusText.textContent = "OFFLINE";
      if (!isFull) {
        showOverlay("SERVER // OFF", "CHESS32 OFFLINE", "ESP32 server was switched to standby or lost power.");
      }
    };
  }

  document.getElementById("resetBtn").addEventListener("click", () => {
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    ws.send(JSON.stringify({ type: "reset" }));
  });

  document.getElementById("soundBtn").addEventListener("click", (e) => {
    soundOn = !soundOn;
    e.target.textContent = soundOn ? "SFX: ON" : "SFX: OFF";
    if (soundOn) playTone(600, 0.05, "triangle", 0.06);
  });

  initBoardState();
  render();
  connectWS();
</script>
</body>
</html>
)rawliteral";

// ===================== HELPERS =====================
void resetSlots() {
  players[0] = {false, 255, "w"};
  players[1] = {false, 255, "b"};
  latestGameState = "";
}

int countPlayers() {
  int c = 0;
  for (int i = 0; i < MAX_PLAYERS; i++) {
    if (players[i].active) c++;
  }
  return c;
}

int findPlayer(uint8_t num) {
  for (int i = 0; i < MAX_PLAYERS; i++) {
    if (players[i].active && players[i].clientId == num) return i;
  }
  return -1;
}

void broadcastPlayers() {
  String json = "{\"type\":\"players\",\"count\":" + String(countPlayers()) + "}";
  for (int i = 0; i < MAX_PLAYERS; i++) {
    if (players[i].active) {
      webSocket.sendTXT(players[i].clientId, json);
    }
  }
}

// ===================== HTTP & WEBSOCKET HANDLERS =====================
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED: {
      int freeIdx = -1;
      for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!players[i].active) {
          freeIdx = i;
          break;
        }
      }

      if (freeIdx == -1) {
        webSocket.sendTXT(num, "{\"type\":\"full\"}");
        Serial.printf("[Chess32] Rejected client %u: Room full\n", num);
        return;
      }

      players[freeIdx].active = true;
      players[freeIdx].clientId = num;

      String welcome = "{\"type\":\"welcome\",\"color\":\"" + players[freeIdx].color +
                       "\",\"players\":" + String(countPlayers());
      if (latestGameState.length() > 0) {
        welcome += ",\"state\":" + latestGameState;
      }
      welcome += "}";

      webSocket.sendTXT(num, welcome);
      Serial.printf("[Chess32] Client %u joined as %s\n", num, players[freeIdx].color.c_str());
      broadcastPlayers();
      break;
    }

    case WStype_DISCONNECTED: {
      int idx = findPlayer(num);
      if (idx != -1) {
        Serial.printf("[Chess32] Player %s disconnected\n", players[idx].color.c_str());
        players[idx].active = false;
        players[idx].clientId = 255;
        if (countPlayers() == 0) {
          latestGameState = ""; // Fresh board when everyone leaves
        }
        broadcastPlayers();
      }
      break;
    }

    case WStype_TEXT: {
      int idx = findPlayer(num);
      if (idx == -1) return;

      String msg = String((char*)payload);

      if (msg.indexOf("\"type\":\"reset\"") != -1) {
        latestGameState = "";
        for (int i = 0; i < MAX_PLAYERS; i++) {
          if (players[i].active) {
            webSocket.sendTXT(players[i].clientId, "{\"type\":\"reset\"}");
          }
        }
        Serial.println("[Chess32] Match reset");
      } else if (msg.indexOf("\"type\":\"move\"") != -1) {
        // Cache latest board state for reconnects
        int stPos = msg.indexOf("\"state\":");
        if (stPos != -1) {
          latestGameState = msg.substring(stPos + 8, msg.length() - 1);
        }
        // Relay move to the opponent
        int opp = (idx == 0) ? 1 : 0;
        if (players[opp].active) {
          webSocket.sendTXT(players[opp].clientId, msg);
        }
      }
      break;
    }

    default:
      break;
  }
}

// ===================== SERVER POWER CONTROL =====================
void startServer() {
  resetSlots();

  WiFi.mode(WIFI_AP);
  // Allow 4 Wi-Fi connections so a 3rd person sees the "Room Full" overlay
  WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 4);

  server.begin();
  webSocket.begin();

  serverActive = true;
  lastBlinkTime = millis();
  Serial.println("[Chess32] Server ACTIVE");
  Serial.print("[Chess32] SSID: "); Serial.println(AP_SSID);
  Serial.print("[Chess32] IP: "); Serial.println(WiFi.softAPIP());
}

void stopServer() {
  webSocket.disconnect();
  webSocket.close();
  server.stop();

  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);

  resetSlots();
  serverActive = false;

  ledState = HIGH;
  digitalWrite(LED_PIN, HIGH);
  Serial.println("[Chess32] Server STOPPED (Standby Mode)");
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  server.on("/", handleRoot);
  webSocket.onEvent(webSocketEvent);

  WiFi.mode(WIFI_OFF);
  serverActive = false;
  ledState = HIGH;
  digitalWrite(LED_PIN, HIGH);

  Serial.println("[Chess32] Booted in STANDBY mode. Press BOOT button to start.");
}

void loop() {
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != buttonState) {
      buttonState = reading;
      if (buttonState == LOW) {
        if (serverActive) stopServer();
        else startServer();
      }
    }
  }
  lastButtonReading = reading;

  if (serverActive) {
    server.handleClient();
    webSocket.loop();

    if (millis() - lastBlinkTime >= BLINK_INTERVAL) {
      lastBlinkTime = millis();
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
    }
  }
}