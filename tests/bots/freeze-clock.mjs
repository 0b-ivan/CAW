// A frozen room keeps its round and its answer clock when no release restarts the
// server: after FREEZE_TIMEOUT_SECONDS (default 60) it restarts itself and restores the
// saved remaining time. CI shortens the timeout so this test does not idle for a minute.
// Usage: node tests/bots/freeze-clock.mjs <base-url> "<command that freezes the server>"
import { execSync } from "node:child_process";

const base = process.argv[2] ?? "http://localhost:8080";
const freezeCommand = process.argv[3];
const wsBase = base.replace(/^http/, "ws");
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const freezeSeconds = Number(process.env.FREEZE_TIMEOUT_SECONDS ?? 60);

function fail(message) {
  console.error(`FAIL: ${message}`);
  process.exit(1);
}

async function until(description, check, timeoutMs = 20000) {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    const result = await check();
    if (result) return result;
    await sleep(50);
  }
  fail(`timed out waiting for: ${description}`);
}

async function openTab(code) {
  const tab = { state: null, token: null, open: false, closed: false };
  tab.ws = new WebSocket(`${wsBase}/ws/${code}`);
  tab.ws.onopen = () => (tab.open = true);
  tab.ws.onclose = () => (tab.closed = true);
  tab.ws.onmessage = (event) => {
    const frame = JSON.parse(String(event.data));
    if (frame.type === "welcome") tab.token = frame.token;
    if (frame.type === "state") tab.state = frame;
  };
  tab.send = (message) => tab.ws.send(JSON.stringify(message));
  await until("socket open", () => tab.open || tab.closed);
  if (!tab.open) fail("socket refused");
  return tab;
}

if (!freezeCommand) fail("missing freeze command");
const response = await fetch(`${base}/api/sessions`, {
  method: "POST",
  headers: { "Content-Type": "application/json" },
  body: JSON.stringify({ language: "en" }),
});
const room = await response.json();
const host = await openTab(room.code);
host.send({ type: "host", token: room.hostToken });
const players = [];
for (const name of ["Ada", "Bert", "Cyra"]) {
  const player = await openTab(room.code);
  player.send({ type: "join", name });
  await until("welcome", () => player.token && player.state);
  players.push(player);
}
host.send({ type: "settings", settings: { hand: 7, rounds: 3, answerSecs: 60, extensionSecs: 0,
                                          jurorSecs: 60, autoSecs: 0, rando: false } });
await sleep(300);
host.send({ type: "start" });
await until("round 1", () => players[0].state.phase === "playing" && players[0].state.left > 0);
const round = players[0].state.round;

execSync(freezeCommand, { stdio: "inherit" });
// Longer than the freeze: in place, an absolute deadline this close would have expired.
await sleep((freezeSeconds + 5) * 1000);
await until("room back after the self-restart",
            async () => (await fetch(`${base}/api/sessions/${room.code}`)).status === 200, 60000);
const back = await openTab(room.code);
back.send({ type: "resume", token: players[0].token });
await until("state after resume", () => back.state);
if (back.state.phase !== "playing" || back.state.round !== round)
  fail("the round moved on while the room was frozen");
if (!(back.state.left > 45000)) fail(`answer clock ran during the freeze (${back.state.left} ms left)`);
console.log(`PASS: round ${round} and ${Math.round(back.state.left / 1000)} s of the answer clock ` +
            "survived a freeze without release restart");
process.exit(0);
